// A controlled orbital range check. The two draws use the same loaded mission,
// inspection camera and distant marker. Only Graphics Setup's range flag changes.
#include "graphics_menu.hpp"
#include "session.hpp"
#include <SDL.h>
#include <algorithm>
#include <iostream>

using namespace woj::mission;
namespace fs=std::filesystem;
int main(int argc,char** argv) try {
    if(argc!=4)throw std::runtime_error("Expected private mission cache, INI and output directory");
    const fs::path assets=argv[1],output=argv[3];
    auto settings=woj::display::parse(woj::display::read_text(argv[2])).settings;
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO)!=0)throw std::runtime_error(SDL_GetError());
    request_opengl_context();request_colour_depth();SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    const auto window=std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)>(
        SDL_CreateWindow("Orbital range fixture",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN),SDL_DestroyWindow);
    if(!window)throw std::runtime_error(SDL_GetError());
    const auto ctx=std::unique_ptr<void,decltype(&SDL_GL_DeleteContext)>(create_opengl_context(window.get()),SDL_GL_DeleteContext);
    auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
    if(world.sky.stars.empty())throw std::runtime_error("Expected an orbital mission");
    s.panel.screen=Screen::flight;s.panel.hud_hidden=s.panel.cockpit_hidden=true;
    s.panel.radio.clear();s.panel.tutorial.clear();s.panel.camera=SceneView{{0,0,0},0,0,0};
    for(auto& a:s.scenario.actors)a.active=false;
    WorldMesh marker;
    marker.vertices={{-1500000,-1500000,0,0,0,0,1,0},{0,1500000,0,0,0,0,1,0},{1500000,-1500000,0,0,0,0,1,0}};
    marker.batches={{-1,0,3}};
    world.sky.lit_models={marker};
    SpacePart part{{0,0,30000000},{16384,0,0,0,16384,0,0,0,16384},{{1,100000,0}}};
    world.sky.regions={{part.position,2200000,{{part}}}};
    Renderer renderer(window.get(),world,assets/"hud.bin");
    renderer.set_presentation({false,false,false,0,false});
    GraphicsMenu menu;menu.begin(settings,{});
    for(bool unlocked:{false,true,false}) {
        menu.select(GraphicsMenu::unlocked,unlocked);
        renderer.set_graphics(woj::display::AntiAliasing::off,woj::display::TextureFiltering::nearest,
                              view_range(menu.candidate),woj::display::Haze::off,false,0);
        renderer.frame(s.scenario,s.flight,s.panel);
        std::vector<unsigned char> pixels(640*480*3);
        glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
        int green=0;
        for(std::size_t i=0;i<pixels.size();i+=3)
            if(pixels[i]<8 && pixels[i+1]>200 && pixels[i+2]<8)++green;
        renderer.capture(output/(unlocked?"orbital-marker-unlocked.ppm":"orbital-marker-original.ppm"));
        std::cout<<(unlocked?"Unlocked":"Original")<<" marker pixels "<<green<<"\n";
        if(unlocked?green<100:green!=0)throw std::runtime_error("Distant marker visibility mismatch");
    }
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
