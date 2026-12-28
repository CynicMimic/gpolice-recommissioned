// Record a real Mission 2 clip and compare the demo bar and simulation with
// the original flight. Run with private settings and audio (docs/DEBUG-TOOLS.md).
#include "debug_tools.hpp"
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <tuple>
#include <vector>

using namespace woj;
using namespace woj::mission;
namespace fs=std::filesystem;

int main(int argc,char** argv) try {
    if(argc!=3)throw std::runtime_error("usage: woj-demo-seek-check MISSION_2_ASSETS NEW_DATA_DIRECTORY");
    const fs::path assets=argv[1],data=argv[2];
    if(!data.is_absolute() || !fs::create_directory(data) || SDL_setenv("XDG_DATA_HOME",argv[2],1))
        throw std::runtime_error("Provide a new absolute directory for the private recording");
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    auto* window=SDL_CreateWindow("Demo seek",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session s(world,assets,audio,false);
    if(s.mission_title()!="Gang Warfare")throw std::runtime_error("Expected Story 2, Gang Warfare");
    Renderer renderer(window,world,assets/"hud.bin");
    auto settings=controls::parse("[DebugKey]\nRecord=KEY_F5\nDemoBrowser=KEY_P\nDemoPause=KEY_K\n"
        "DemoForward=KEY_RIGHT\nDemoBack=KEY_LEFT\nDemoStart=KEY_HOME\nDemoEnd=KEY_END\nFreeCamera=KEY_F2\n").settings;
    settings.controller=settings.mouse=false;
    controls::Controls keys(settings,window);
    debug::DebugTools::Host host;
    host.number=2;
    debug::DebugTools tools(settings,s,audio,assets.filename().string(),0,host);

    // A synthetic press lasts one Controls::field. Finish every slice of a
    // seek before sampling the simulation or sending the next input.
    auto tick=[&](SDL_Scancode key=SDL_SCANCODE_UNKNOWN,unsigned pad=0) {
        if(key!=SDL_SCANCODE_UNKNOWN) {
            SDL_Event e{};
            e.type=SDL_KEYDOWN;
            e.key.keysym.scancode=key;
            keys.handle(e);
        }
        auto in=keys.field(tools.context(s.panel.screen,keys),true);
        if(pad)in.player.pad=pad;
        tools.field(keys,in,keys.navigation(),renderer,true);
        while(tools.frame(keys,s.panel)) {}
    };
    auto state=[&] {
        const auto& p=s.flight.position;
        return std::make_tuple(s.panel.elapsed_fields,s.scenario.source_clock(),s.scenario.randomState(),
                               p.x,p.y,p.z,s.flight.yaw);
    };
    constexpr unsigned start=41,length=650;
    std::vector<decltype(state())> flight{state()};
    for(unsigned i=0;i<start+length;++i) {
        // Coast, thrust, turn right, then thrust again.
        const unsigned pad=i<start ? 0 : (i>=156 && i<406 ? 128 : 1);
        tick(i==start?SDL_SCANCODE_F5:SDL_SCANCODE_UNKNOWN,pad);
        if(s.panel.screen==Screen::training) {
            // Panel ticks are absent from the flight journal.
            for(int n=0;n<50;++n)tick();
            tick(SDL_SCANCODE_RETURN);
        }
        if(s.panel.screen!=Screen::flight || s.panel.elapsed_fields!=i+1)
            throw std::runtime_error("Recording interrupted at field "+std::to_string(i));
        flight.push_back(state());
    }
    tick(SDL_SCANCODE_ESCAPE);
    tick(SDL_SCANCODE_P); // Opening the browser saves the active clip.
    tick(SDL_SCANCODE_RETURN);
    bool ok=true;
    auto check=[&](unsigned position,bool paused) {
        const auto& bar=s.panel.demo_bar;
        if(!bar)throw std::runtime_error("Demo bar missing: "+tools.state());
        const auto& expected=flight.at(start+position);
        const bool match=bar->position==position/50.0 && bar->total==length/50.0 && bar->paused==paused &&
                         state()==expected;
        const auto& p=s.flight.position;
        std::cout<<(match?"PASS ":"FAIL ")<<tools.state()<<" elapsed "<<s.panel.elapsed_fields
                 <<" expected "<<start+position<<" clock "<<s.scenario.source_clock()<<std::setprecision(17)
                 <<" xyz "<<p.x<<' '<<p.y<<' '<<p.z<<'\n';
        ok&=match;
    };
    check(0,false);
    for(int i=0;i<115;++i)tick();
    tick(SDL_SCANCODE_K);
    check(115,true);
    tick(SDL_SCANCODE_RIGHT); // No Home or other rebuild since playback began.
    check(365,true);
    tick(SDL_SCANCODE_LEFT);
    check(115,true);
    tick(SDL_SCANCODE_F2);
    if(!tools.camera_active())throw std::runtime_error("Free camera did not engage");
    tick(SDL_SCANCODE_K); // Resuming consumes the first of 17 more fields.
    for(int i=1;i<17;++i)tick();
    check(132,false);
    tick(SDL_SCANCODE_RIGHT);
    check(382,false);
    tick(SDL_SCANCODE_K);
    tick(SDL_SCANCODE_END);
    check(length,true);
    tick(SDL_SCANCODE_HOME); // Leave from a different position than the live flight.
    check(0,true);
    tick(SDL_SCANCODE_ESCAPE);
    if(s.panel.demo_bar || tools.camera_active() || s.panel.screen!=Screen::pause || state()!=flight.back())
        throw std::runtime_error("Leaving playback did not restore the paused flight");
    return ok?0:1;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 2;
}
