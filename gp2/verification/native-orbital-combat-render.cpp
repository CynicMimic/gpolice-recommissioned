#include "session.hpp"
#include <iostream>
#include <stdexcept>

using namespace woj::mission;
int main(int argc,char** argv)try {
    if(argc!=3)return 2;
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    auto* window=SDL_CreateWindow("Private Low Orbit combat check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    const std::filesystem::path assets=argv[1],output=argv[2];
    std::filesystem::create_directories(output);
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,false);
    Renderer renderer(window,world,assets/"hud.bin");
    for(int i=0;i<3;++i){session.field(1);session.field(0);session.field(0);}
    for(int i=0;i<75;++i)session.field(0);
    auto& victim=session.scenario.actors.at(5);
    if(!victim.active || victim.model!=8729 || !world.fragments.count(victim.model))
        throw std::runtime_error("Expected the active Low Orbit SHP 8729");
    // Retain the ship's original hierarchy and pose as it crosses the
    // normal damage/removal boundary in front of the Corsair.
    const auto& basis=session.flight.corsair.basis;
    constexpr double distance=48000;
    victim.position={session.flight.position.x+distance*basis[6]/16384.,
                     session.flight.position.y+distance*basis[7]/16384.,
                     session.flight.position.z+distance*basis[8]/16384.};
    session.scenario.damage(victim.id,victim.hull,session.scenario.player_id);
    session.field(0);
    if(!victim.destroyed || victim.active || session.panel.fragments.empty())
        throw std::runtime_error("Orbital combat death did not create hull fragments");
    auto frame=[&]{
        renderer.frame(session.scenario,session.flight,session.panel);
        std::vector<std::uint8_t> pixels(640*480*3);
        glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
        return pixels;
    };
    unsigned visible_frames=0,peak_secondary=0;
    int split_field=-1;
    for(int field=0;field<230;++field){
        auto& pieces=session.panel.fragments;
        const int primary=std::count_if(pieces.begin(),pieces.end(),[](const auto& f){return f.primary;});
        const unsigned secondary=pieces.size()-primary;
        const bool first_split=secondary && split_field<0;
        if(first_split)split_field=field;
        peak_secondary=std::max(peak_secondary,secondary);
        if(field==0 || field==3 || field==8 || first_split) {
            // Isolate the hull pieces from overlapping flares and smoke.
            auto effects=std::move(session.panel.effects);
            auto full=frame();
            auto saved=std::move(pieces);
            auto empty=frame();
            pieces=std::move(saved);
            if(frame()!=full)throw std::runtime_error("Restored orbital fragments changed the frame");
            unsigned count=0;
            for(std::size_t i=0;i<full.size();i+=3)
                if(full[i]!=empty[i] || full[i+1]!=empty[i+1] || full[i+2]!=empty[i+2])++count;
            session.panel.effects=std::move(effects);
            frame();renderer.capture(output/(std::to_string(field)+".ppm"));
            std::cout<<"field "<<field<<" primary "<<primary<<" secondary "<<secondary<<" fragment_pixels "<<count<<'\n';
            visible_frames+=count>=10;
        }
        session.field(0);
    }
    if(visible_frames<2 || !peak_secondary || !session.panel.fragments.empty())
        throw std::runtime_error("Incomplete orbital debris render or expiry");
    std::cout<<"visible_frames "<<visible_frames<<" first_split "<<split_field<<" peak_secondary "<<peak_secondary<<'\n';
    SDL_DestroyWindow(window);SDL_Quit();return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
