// Projection regression fixture: actual cockpit assets on an empty scene.
// Fixture-only removal of scenery makes exact before/after comparison specific
// to the independent close cockpit projection, rather than city depth changes.
#include "session.hpp"
#include <SDL.h>
#include <iostream>
#include <sstream>
using namespace woj::mission;
namespace fs=std::filesystem;
int main(int argc,char** argv)try {
    if(argc!=4)return 2;
    const auto assets=fs::absolute(argv[1]),out=fs::absolute(argv[2]);
    const int gl_version=std::stoi(argv[3]);fs::create_directories(out);
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    select_opengl_version(gl_version);request_colour_depth();request_opengl_context();
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
    auto* window=SDL_CreateWindow("Private cockpit projection",0,0,1280,720,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window)throw std::runtime_error(SDL_GetError());
    create_opengl_context(window);
    auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
    bool pressed=false;for(int i=0;i<200;++i){unsigned pad=s.panel.screen==Screen::training&&!pressed?1:0;pressed=pad;s.field(pad);}
    s.panel.screen=Screen::flight;s.panel.hud_hidden=true;s.panel.cockpit_hidden=false;s.panel.external=false;s.panel.camera.reset();
    s.flight.cockpit_visible=true;
    s.panel.radio.clear();s.panel.tutorial.clear();s.panel.debug_status.clear();s.panel.explosions.clear();
    s.panel.effects.clear();s.panel.wide_effects.clear();s.panel.fragments.clear();s.panel.wide_fragments.clear();
    s.panel.lights.clear();s.panel.wide_lights.clear();s.panel.craft_glow_scales.clear();s.panel.camera_shake={};s.panel.wide_shake={};
    s.panel.destruction_flash={};s.panel.space_dust={};s.panel.debris=nullptr;s.panel.asteroids=nullptr;
    const bool orbital=!world.sky.stars.empty();world.sky={};
    if(orbital)world.sky.stars.push_back({0,0,32767,0,0,0,0}); // retain orbital projection without visible stars
    world.regions.clear();world.regions.resize(1);world.regions[0].sky_colour={0,0,0};s.panel.world_region=0;
    for(auto& actor:s.scenario.actors)actor.active=false;s.scenario.civilians.slots.clear();
    s.flight.projectiles.clear();
    Renderer renderer(window,world,assets/"hud.bin");
    woj::display::Settings cfg;cfg.shadows=0;cfg.vsync=false;cfg.view_depth=woj::display::ViewDepth::further;
    renderer.set_graphics(woj::display::AntiAliasing::off,woj::display::TextureFiltering::nearest,view_range(cfg),woj::display::Haze::off,false,0);
    renderer.set_shadows(cfg);
    std::ostringstream state;s.report(state);
    for(int wide=0;wide<2;++wide) {
        SDL_SetWindowSize(window,1280,wide?540:720);
        for(int completed=0;completed<2;++completed) {
            renderer.set_presentation({true,true,bool(completed),wide?90:80,true});
            renderer.frame(s.scenario,s.flight,s.panel);
            const auto name=std::string(wide?"21x9-fov90":"16x9-fov80")+(completed?"-completed":"-original");
            renderer.capture(out/(name+".ppm"));std::cout<<name<<'\n';
        }
    }
    std::ostringstream after;s.report(after);
    if(state.str()!=after.str())throw std::runtime_error("render changed simulation state");
    if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error");
    std::cout<<"vehicle "<<int(s.flight.inventory.vehicle)<<" orbital "<<orbital<<" render state unchanged\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
