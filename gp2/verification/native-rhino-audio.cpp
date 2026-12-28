// Exercise the actual game mixer with private Story 7 and 21 imports.
#include "session.hpp"
#include "weapon_audio.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace woj::mission;
namespace fs=std::filesystem;

static bool audible;
extern "C" int __wrap_SDL_QueueAudio(SDL_AudioDeviceID,const void* data,Uint32 bytes) {
    const auto* pcm=static_cast<const int16_t*>(data);
    audible|=std::any_of(pcm,pcm+bytes/2,[](int16_t v){return v!=0;});
    return 0;
}
static void check(bool ok,const char* what) {
    if(!ok)throw std::runtime_error(what);
}

static void brakes(const SteeringTables& tables) {
    std::array<RoadProbe,3> road;
    road.fill({650,true,{0,16384,0}});
    // Supply an independent incoming speed on every tick, as in the PAL probe.
    for(int speed:{4000,4001,6000,6001,-1666,-1667,-2500,-2501}) {
        RhinoMotion r;
        auto tick=[&](int v,unsigned pad) {
            r.velocity={0,0,v};
            r.forward=v;
            r.update(tables,pad,20,road);
        };
        tick(speed,4);
        const int state=speed>6000 || speed< -2500 ? 1 : speed>4000 || speed< -1666 ? 2 : 0;
        check(r.skid_state==state,"brake threshold");
        if(!state)check(!r.skid_pitch,"slow skid");
        if(state==2)check(r.skid_pitch==256,"low skid pitch");
        if(state==1)check(r.skid_pitch>=346 && r.skid_pitch<=365,"high skid pitch");
        for(int i=1;i<=20;++i) {
            tick(speed,4);
            check(bool(r.skid_pitch)==(state && std::abs(speed)>=2400 && i%10==9),"held skid cadence");
        }
        tick(2000,4);
        check(!r.skid_state && !r.skid_pitch,"rolling stop");
        tick(7000,0);
        check(!r.skid_pitch,"brake release");
    }
    RhinoMotion air;
    air.forward=6500;
    road.fill({1500,true,{0,16384,0}});
    air.update(tables,4,20,road);
    check(!air.skid_pitch,"airborne brake");
}

static void handover(const fs::path& dir,const fs::path& pad,bool remastered) {
    auto world=load_world(dir/"world.bin");
    MissionAudio audio(dir/"audio",remastered);
    Session s(world,dir,audio,true);
    std::ifstream input(pad);
    bool venom=false;
    for(std::string line;std::getline(input,line);) {
        std::istringstream row(line);
        std::string cmd;
        unsigned n,mask;
        if(!(row>>cmd) || cmd!="run")continue;
        check(bool(row>>n>>std::hex>>mask) && n<=10000,"pad row");
        while(n--) {
            s.field(mask);
            if(s.flight.inventory.vehicle==PlayerVehicle::venom)venom|=audio.player_engine_running();
            if(s.flight.inventory.vehicle!=PlayerVehicle::rhino)continue;
            check(venom && !audio.player_engine_running() && audio.player_engine_running("engine-782"),
                  "Venom to Rhino change");
            std::cout<<"Story 7 handover at field "<<s.fields<<'\n';
            auto restore=s.capture_flight();
            s.restart();
            s.field(0);
            check(audio.player_engine_running() && !audio.player_engine_running("engine-782"),"restart");
            restore();
            audio.restart();
            s.field(0);
            check(audio.player_engine_running("engine-782"),"restore");
            return;
        }
    }
    throw std::runtime_error("Story 7 did not reach the Rhino");
}

static void driving(const fs::path& dir,const fs::path& scratch,bool remastered) {
    const auto root=dir/"audio";
    const auto clips=remastered ? root : root/"original";
    auto world=load_world(dir/"world.bin");
    // Isolate the three events at the SDL queue. The temporary mixer has
    // a silent engine, zero music and no NPC, speech or other effect clips.
    const auto out=scratch/(remastered?"on":"off");
    check(fs::create_directory(out),"use a new private scratch directory");
    fs::create_directory_symlink(root/"music",out/"music");
    const uint32_t silence[35]={22050,0x00100001,64};
    std::ofstream(out/"engine.pcm",std::ios::binary).write(reinterpret_cast<const char*>(silence),sizeof silence);
    for(const auto* key:{"weapon-1217.pcm","weapon-1233.pcm","weapon-1270.pcm"})
        fs::create_symlink(clips/key,out/key);
    MissionAudio audio(out);
    audio.levels(0,6,0,1);
    Session s(world,dir,audio,false);
    auto tick=[&](unsigned mask){audible=false;s.field(mask);};
    for(int i=0;i<60;++i)tick(1);
    check(!audible && s.flight.rhino.forward>4000,"Story 21 approach");
    tick(0x1000);
    check(s.flight.rhino.skid_pitch && audible,"no skid mixed");
    audio.silence();
    tick(0x100);
    check(s.flight.secondary_shots && audible && !s.flight.rhino.skid_pitch,"no mortar mixed");
    s.restart();
    for(int i=0;i<1500;++i) {
        tick(1);
        if(!s.flight.rhino.crash_skid || !s.flight.rhino.crash_volume)continue;
        check(audible,"no crash mixed");
        std::cout<<"Story 21 skid, mortar and impact at driving field "<<i+1<<'\n';
        return;
    }
    throw std::runtime_error("no Story 21 impact");
}

int main(int argc,char** argv) try {
    if(argc!=5 || SDL_Init(SDL_INIT_AUDIO))return 2;
    const auto seven=fs::absolute(argv[1]),road=fs::absolute(argv[2]);
    brakes(load_steering_tables(road/"steering.bin"));
    const WeaponRequest mortar{WeaponEffect::missile,Muzzle::payload,18};
    auto sounds=launch_weapon_sounds(PlayerVehicle::rhino,mortar,true);
    check(sounds.size()==1 && sounds[0].resource==1233 && sounds[0].volume==80 && sounds[0].pitch==280,"mortar");
    for(bool remaster:{false,true}) {
        driving(road,argv[4],remaster);
        handover(seven,argv[3],remaster);
    }
    SDL_Quit();
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
