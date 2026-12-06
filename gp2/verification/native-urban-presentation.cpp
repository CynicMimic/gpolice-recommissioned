#include "session.hpp"
#include <iostream>
#include <stdexcept>

using namespace woj::mission;
using Pixels=std::vector<std::uint8_t>;

static unsigned changed(const Pixels& a,const Pixels& b) {
    unsigned count=0;
    for(std::size_t i=0;i<a.size();i+=3)
        if(a[i]!=b[i] || a[i+1]!=b[i+1] || a[i+2]!=b[i+2])++count;
    return count;
}

static void check(SDL_Window* window,const std::filesystem::path& assets,bool police) {
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,false);
    Renderer renderer(window,world,assets/"hud.bin");
    auto frame=[&] {
        renderer.frame(session.scenario,session.flight,session.panel);
        Pixels pixels(640*480*3);
        glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
        return pixels;
    };
    auto verify=[&](const char* label,const Pixels& normal,const Pixels& altered) {
        const unsigned difference=changed(normal,altered);
        if(difference<20 || frame()!=normal)throw std::runtime_error(std::string(label)+" draw or restore failed");
        std::cout<<label<<" "<<difference<<" changed pixels, exact restore\n";
    };
    if(police) {
        for(int f=0;f<290;++f)session.field(0);
        auto baseline=frame();
        auto saved=session.panel.craft_glow_scales;
        int pairs=0;
        for(const auto& actor:session.scenario.actors) {
            if(!actor.active)continue;
            int count=0;
            for(int i=0;i<4;++i)if((actor.special_effects[i]&31)==8) {
                session.panel.craft_glow_scales[actor.id][i]=0;
                ++count;
            }
            if(count==2)++pairs;
        }
        if(pairs!=8)throw std::runtime_error("Movie 3 police beacon pairs");
        auto altered=frame();
        session.panel.craft_glow_scales=std::move(saved);
        verify("police beacons",baseline,altered);
        for(int f=290;f<1539;++f)session.field(0);
        baseline=frame();
        const auto* original=session.panel.collision;
        auto closed=*original;
        for(auto& gate:closed.gates)gate.open=false;
        session.panel.collision=&closed;
        altered=frame();
        session.panel.collision=original;
        verify("tunnel gate",baseline,altered);
    } else {
        for(int f=0;f<1041;++f)session.field(0);
        for(const auto& actor:session.scenario.actors) {
            if(actor.actor_class==4 && actor.engine_light.radius)
                throw std::runtime_error("Ground MOB registered an aircraft point light");
        }
        const auto baseline=frame();
        // Keep all geometry, the original lamp clock, camera and moving lights
        // fixed and change only the two imported static lamp strengths.
        std::vector<std::pair<CityLamp*,std::uint8_t>> lamps;
        for(auto& region:world.regions)for(auto& group:region.geometry.light_groups)
            for(auto& lamp:group.lamps)if(lamp.strength) {
                lamps.emplace_back(&lamp,lamp.strength);lamp.strength=0;
            }
        const auto altered=frame();
        for(auto [lamp,strength]:lamps)lamp->strength=strength;
        verify("GRD lamps",baseline,altered);
    }
}

int main(int argc,char** argv)try {
    if(argc!=3)return 2;
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    auto* window=SDL_CreateWindow("Private urban presentation check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    check(window,argv[1],false);
    check(window,argv[2],true);
    SDL_DestroyWindow(window);SDL_Quit();
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
