// Freeze all game and camera state while testing a retail placed-object substitution.
#include "session.hpp"
#include "flight_geometry.hpp"
#include <iostream>
#include <fstream>

using namespace woj::mission;
int main(int argc,char**argv) try {
    if(argc!=4) throw std::runtime_error("Expected asset directory, entity ID and capture directory");
    if(SDL_Init(SDL_INIT_AUDIO|SDL_INIT_VIDEO)!=0) throw std::runtime_error(SDL_GetError());
    const std::filesystem::path assets=argv[1],out=argv[3];
    const int id=std::stoi(argv[2]);
    auto world=load_world(assets/"world.bin");
    SDL_Window* window=SDL_CreateWindow("Placed scenery check",0,0,640,504,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window) throw std::runtime_error(SDL_GetError());
    auto context=SDL_GL_CreateContext(window);
    if(!context) throw std::runtime_error(SDL_GetError());
    {
        MissionAudio audio(assets/"audio");
        Session game(world,assets,audio,false);
        // Use the fixed inspection camera even when this mission opens with a scripted view.
        game.scenario.returnPlayerView();
        const auto& a=game.scenario.actors.at(id);
        if(a.actor_class!=6) throw std::runtime_error("Expected a placed city object");
        const auto pos=flight_math::fixed(a.spawn);
        int region=-1;
        unsigned triangles=0;
        for(unsigned i=0;i<world.regions.size();++i) for(const auto& s:world.regions[i].placed_ranges) {
            if(s.key!=CollisionData::PlacementKey{pos[0]>>7,pos[2]>>7}) continue;
            region=int(i);triangles+=s.count/3;
        }
        if(region<0 || !triangles) throw std::runtime_error("No authored drawable at this location");
        game.panel.world_region=region;
        game.flight.position={a.spawn.x,a.spawn.y+35000,a.spawn.z-18000};
        game.flight.yaw=0;game.flight.pitch=-1.1;
        Renderer renderer(window,world,assets/"hud.bin");
        auto capture=[&](const char* file) {
            renderer.frame(game.scenario,game.flight,game.panel);
            renderer.capture(out/file);
        };
        capture("before.ppm");
        auto collision=game.panel.collision;
        if(!collision->set_replacement(region,a.model,a.hierarchy,pos)) throw std::runtime_error("No matching collider");
        if(a.hierarchy) game.scenario.placed_replacements[{region,pos[0]>>7,pos[2]>>7}]=a.hierarchy;
        capture("after.ppm");
        collision->restore_instances();
        game.scenario.placed_replacements.clear();
        capture("restored.ppm");
        std::cout<<triangles<<" original triangles, model "<<a.model<<" to "<<a.hierarchy<<"\n";
    }
    SDL_GL_DeleteContext(context);SDL_DestroyWindow(window);SDL_Quit();
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<"\n";return 1;}
