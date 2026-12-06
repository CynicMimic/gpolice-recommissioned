#include "session.hpp"
#include "hud-presentation.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;

int main(int argc,char** argv) try {
    const auto presentation = fixture_hud_presentation(argc, argv);
    if(argc!=3)return 2;
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    auto window=SDL_CreateWindow("Private urban radar",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    const std::filesystem::path assets=argv[1],out=argv[2];
    std::filesystem::create_directories(out);
    auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    Session session(world,assets,audio,false);
    Renderer renderer(window,world,assets/"hud.bin");
    renderer.set_presentation(presentation);
    for(int i=0;i<120;++i) {
        const unsigned pad=session.panel.screen==Screen::training && i%2 ? 1 : 0;
        session.field(pad);
    }
    auto frame=[&] {
        renderer.frame(session.scenario,session.flight,session.panel);
        std::vector<unsigned char> pixels(640*480*3);
        glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
        return pixels;
    };
    auto difference=[](const auto& a,const auto& b) {
        unsigned changed=0;
        for(unsigned i=0;i<a.size();i+=3)
            changed+=a[i]!=b[i] || a[i+1]!=b[i+1] || a[i+2]!=b[i+2];
        return changed;
    };
    if(session.panel.screen!=Screen::flight || !session.panel.radar.last_clock)throw std::runtime_error("Missing urban HUD");
    const auto tables=load_steering_tables(assets/"steering.bin");
    const auto natural=frame();
    renderer.capture(out/"ordinary.ppm");
    auto& radar=session.panel.radar;
    const int angle=radar.angle,last=radar.last_clock;
    session.field(8);
    for(int i=0;i<25;++i)session.field(0);
    if(radar.angle!=angle || radar.last_clock!=last)throw std::runtime_error("Paused radar advanced");
    session.field(8);
    if(difference(natural,frame()))throw std::runtime_error("Resume changed HUD pixels");
    radar.advance(tables,last+250);
    if(difference(natural,frame())<8)throw std::runtime_error("Sweep invisible");
    radar.angle=0;
    radar.contacts.clear();
    const auto empty=frame();
    radar.add(tables,{-18,3},27000,1,2,true,false,false,false);
    radar.add(tables,{20,-4},0,0,3,false,false,false,true);
    radar.distant(tables,250000,350000,0,200);
    auto contacts=frame();
    const auto changed=difference(empty,contacts);
    if(changed<20 || difference(contacts,frame()))throw std::runtime_error("Contact pixels absent or unstable");
    renderer.capture(out/"controlled.ppm");
    std::cout<<session.mission_title()<<" passed 120 fields, pause/resume, sweep, ground/air contacts, redraw; "<<changed<<" contact pixels\n";
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
