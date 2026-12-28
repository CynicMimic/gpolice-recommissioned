// S25 Normal, from briefing. Use the recorded story-25.pad and original import.
#include "session.hpp"
#include "render.hpp"
#include <array>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace woj::mission;

int main(int argc,char** argv) try {
    if(argc!=3)throw std::runtime_error("Expected S25 import and pad");
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    auto* window=SDL_CreateWindow("Low Orbit",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    const std::filesystem::path assets=argv[1];
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session s(world,assets,audio,true,{},100000,woj::display::TrafficDensity::high,1);
    auto& sc=s.scenario;
    Renderer renderer(window,world,assets/"hud.bin");
    using namespace woj::display;
    renderer.set_graphics(AntiAliasing::off,TextureFiltering::nearest,{},Haze::original,true,0);
    const bool motion=renderer.prepare_motion();
    auto frame=[&](bool blur=false) {
        if(blur)renderer.motion_frame(sc,s.flight,s.panel,1,nullptr);
        else renderer.frame(sc,s.flight,s.panel);
        std::vector<unsigned char> pixels(640*480*3);
        glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
        return pixels;
    };
    auto diff=[](const auto& a,const auto& b) {
        int count=0;
        // Exclude the top text and both radar displays.
        for(int y=80;y<400;++y)for(int x=160;x<480;++x) {
            const int k=(y*640+x)*3;
            count+=a[k]!=b[k] || a[k+1]!=b[k+1] || a[k+2]!=b[k+2];
        }
        return count;
    };
    constexpr steering::Matrix identity{16384,0,0,0,16384,0,0,0,16384};
    std::array<int,9> peak{},first{};
    int pointers=0,arrows=0,obscured=0,uncovered=0,blur_pixels=0;
    std::ifstream input(argv[2]);
    unsigned count,mask;
    std::string op;
    while(input>>op>>count>>std::hex>>mask>>std::dec) {
        if(op!="run" || !count || count>100000)throw std::runtime_error("Invalid run");
        while(count-- && s.fields<14100) {
            if(motion && s.fields==13999)renderer.record_shutter_open(sc,s.flight,s.panel);
            s.field(mask);
            if(s.fields>=12686)for(int id=12;id<=20;++id) {
                const auto& a=sc.actors.at(id);
                if(a.model!=8731 || !a.active)throw std::runtime_error("Expected tower group");
                if(a.steering.active) {
                    if(!first[id-12])first[id-12]=s.fields;
                    if(a.steering.orientation!=identity)throw std::runtime_error("Invalid tower basis");
                }
            }
            if(s.fields==250 || s.fields==12686) {
                const bool arrow=s.fields==12686;
                for(bool hd:{false,true}) {
                    Presentation p{};p.hd_instruments=hd;
                    renderer.set_presentation(p);
                    const auto visible=frame();
                    auto& target=sc.actors[sc.player_id].target;
                    const int saved=target;
                    target=-1;
                    const int pixels=diff(visible,frame());
                    target=saved;
                    if(!pixels || diff(visible,frame()))throw std::runtime_error("Missing or unstable waypoint cue");
                    (arrow?arrows:pointers)+=pixels;
                }
                renderer.set_presentation({});
            }
            if(s.fields<12800 || s.fields%100)continue;
            auto tower_pixels=[&](int id,const auto& normal,bool blur=false) {
                auto& model=sc.actors[id].model;
                const int saved=model;
                model=-1; // Skip only this actor mesh. Retain the contact and HUD.
                const int pixels=diff(normal,frame(blur));
                model=saved;
                return pixels;
            };
            if(motion && s.fields==14000)
                blur_pixels=tower_pixels(12,frame(true),true);
            const auto normal=frame();
            for(int id=12;id<=20;++id) {
                const int n=tower_pixels(id,normal);
                peak[id-12]=std::max(peak[id-12],n);
                if(n)continue;
                ++obscured;
                const auto* saved=s.panel.asteroids;
                s.panel.asteroids=nullptr;
                uncovered+=tower_pixels(id,frame())>0;
                s.panel.asteroids=saved;
            }
        }
        if(s.fields>=14100)break;
    }
    if(s.fields!=14100 || !arrows || !pointers || (motion && !blur_pixels))
        throw std::runtime_error("Incomplete flight or missing motion pixels");
    for(int i=0;i<9;++i) {
        std::cout<<"tower "<<i+12<<" first drift "<<first[i]<<" peak pixels "<<peak[i]<<"\n";
        if(!first[i] || peak[i]<4)throw std::runtime_error("Invisible drifting tower");
    }
    std::cout<<"pointers "<<pointers<<" arrows "<<arrows<<" obscured "<<obscured
             <<" uncovered "<<uncovered<<" motion "<<(motion?blur_pixels:-1)<<"\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 1;
}
