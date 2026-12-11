// Disc-derived controlled views. Camera/placement changes are fixture-only.
// Each call loads a mission cache, acknowledges tutorials, lifts the player's
// real craft above its starting surface and takes a free-camera view of it.
#include <algorithm>
#include <chrono>
#include "session.hpp"
#include <SDL.h>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
using namespace woj::mission;
namespace fs=std::filesystem;
int main(int argc,char** argv)try{
    if(argc<3 || argc>6)return 2;
    if(argc>=5)select_opengl_version(std::stoi(argv[4]));const fs::path assets=fs::absolute(argv[1]),out=fs::absolute(argv[2]);fs::create_directories(out);
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    request_opengl_context();request_colour_depth();SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
    auto* window=SDL_CreateWindow("Private GP2 shadow scenes",0,0,1280,720,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window||!SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
    bool pressed=false;for(int i=0;i<200;++i){const unsigned pad=s.panel.screen==Screen::training&&!pressed?1:0;pressed=pad;s.field(pad);}
    s.panel.screen=Screen::flight;s.panel.hud_hidden=true;s.panel.cockpit_hidden=true;
    s.panel.radio.clear();s.panel.tutorial.clear();s.panel.debug_status.clear();s.panel.explosions.clear();
    if(argc>=4 && std::string(argv[3])=="cockpit") {
        // Cockpit shadows (docs/SHADOWS.md#cockpit-shadows): the pilot's own
        // view, with a real mission craft moved 1,500 units straight above
        // the player, then swept along the view direction so its shadow's
        // edge crosses the cockpit. Placement changes are fixture-only.
        s.panel.screen=Screen::flight;s.panel.hud_hidden=true;s.panel.cockpit_hidden=false;
        s.panel.radio.clear();s.panel.tutorial.clear();s.panel.debug_status.clear();
        s.panel.camera.reset();s.panel.external=false;
        MissionActor* above=nullptr;
        for(auto& a:s.scenario.actors)
            if(a.id!=s.scenario.player_id && a.active && !a.destroyed && world.models.count(a.model) &&
               (a.actor_class==1||a.actor_class==3||a.actor_class==4||a.actor_class==5||a.actor_class==15)){above=&a;break;}
        if(!above)throw std::runtime_error("no mission craft to place above the player");
        const auto view=scene_view(s.flight,false,std::nullopt);
        const Vec3 forward{std::sin(view.yaw),0,std::cos(view.yaw)};
        Renderer renderer(window,world,assets/"hud.bin");
        renderer.set_presentation({true,true,true,80,true});
        renderer.set_graphics(woj::display::AntiAliasing::off,woj::display::TextureFiltering::trilinear,
            view_range(woj::display::Settings{}),woj::display::Haze::original,false,35);
        auto place=[&](double ahead){above->position={s.flight.position.x+forward.x*ahead,s.flight.position.y+1500,s.flight.position.z+forward.z*ahead};};
        place(0);
        std::ostringstream state;s.report(state);
        const auto radius=world.model_radii.find(above->model);
        std::cout<<"vehicle "<<int(s.flight.inventory.vehicle)<<" caster actor "<<above->id<<" model "<<above->model<<" class "<<above->actor_class
                 <<" radius "<<(radius==world.model_radii.end()?-1.:double(radius->second))<<" forward "<<forward.x<<' '<<forward.z<<'\n';
        // set_shadows makes a new shadow renderer, whose first frame with a
        // caster measures a fixed cockpit's reach. The picture is its second
        // frame, which uses that reach, so a sweep that matches pictures of
        // always-captured first frames shows the skipped frames lost nothing.
        auto frame=[&](const std::string& name){renderer.frame(s.scenario,s.flight,s.panel);
            renderer.frame(s.scenario,s.flight,s.panel);renderer.capture(out/(name+".ppm"));
            const auto st=renderer.shadow_stats();std::cout<<name<<" casters "<<st.casters<<" cockpit "<<st.cockpit<<" draws "<<st.draws<<" cockpit_draws "<<st.cockpit_draws<<" reach "<<st.cockpit_reach<<'\n';};
        woj::display::Settings cfg;
        for(int setting:{0,2,3,5}){cfg.shadows=setting;renderer.set_shadows(cfg);frame("cockpit-"+std::to_string(setting));}
        // Each position at Low and Medium: their difference is the cockpit
        // shadow alone, plus the mission craft's shadow on the world.
        for(int ahead=-4000;ahead<=4000;ahead+=500) {
            place(ahead);const auto name="sweep"+std::string(ahead<0?"-":"+")+std::to_string(std::abs(ahead));
            cfg.shadows=2;renderer.set_shadows(cfg);frame(name+"-low");
            cfg.shadows=3;renderer.set_shadows(cfg);frame(name);
        }
        place(0);
        // Worst case: the craft straight overhead. Each setting draws the
        // same view 120 times, finishing the GPU work every frame.
        for(int setting:{2,3}) {
            cfg.shadows=setting;renderer.set_shadows(cfg);
            for(int i=0;i<10;++i){renderer.frame(s.scenario,s.flight,s.panel);glFinish();}
            std::vector<double> ms;
            for(int i=0;i<120;++i) {
                const auto t0=std::chrono::steady_clock::now();renderer.frame(s.scenario,s.flight,s.panel);glFinish();
                ms.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count());
            }
            std::sort(ms.begin(),ms.end());
            std::cout<<"overhead-timing setting "<<setting<<" median_ms "<<ms[ms.size()/2]<<" p90_ms "<<ms[ms.size()*9/10]<<'\n';
        }
        std::ostringstream after;s.report(after);
        if(state.str()!=after.str())throw std::runtime_error("rendering changed the reported simulation state");
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error after GP2 cockpit scene");
        std::cout<<"render state unchanged\n";return 0;
    }
    const auto original=s.flight.position;
    // Ground vehicles remain close enough for leg/body contact shadows; the
    // controlled flying-craft view raises them 6,000 units above the start.
    const bool ground=s.flight.inventory.vehicle==PlayerVehicle::raptor||s.flight.inventory.vehicle==PlayerVehicle::rhino;
    const bool stage=argc>=4 && std::string(argv[3])=="stage";
    if(!ground || stage)s.flight.position.y+=6000;
    const auto focus=s.flight.position;
    const Vec3 eye{focus.x+14000,focus.y+14000,focus.z+18000};
    s.panel.camera=SceneView{eye,std::atan2(focus.x-eye.x,focus.z-eye.z),std::atan2(focus.y-3000-eye.y,std::hypot(focus.x-eye.x,focus.z-eye.z)),0};
    s.panel.external=true;
    if(stage) {
        // The actual spawn rooms can hide the ground from an external camera,
        // and Low Orbit has no road. A synthetic receiver isolates each real
        // craft's silhouette without pretending this is ordinary gameplay.
        world.sky={};world.regions.clear();world.regions.resize(1);s.panel.world_region=0;
        auto& region=world.regions[0];region.play_bounds.max.y=196608;
        const float y=original.y-2500;
        auto v=[&](float x,float z){return WorldVertex{float(focus.x)+x,y,float(focus.z)+z,0,0,.55f,.58f,.6f};};
        region.geometry.vertices={v(-60000,-60000),v(60000,-60000),v(60000,60000),v(-60000,-60000),v(60000,60000),v(-60000,60000)};
        region.geometry.batches={{-1,0,6}};
        for(auto& actor:s.scenario.actors)if(actor.id!=s.scenario.player_id)actor.active=false;
        s.scenario.civilians.slots.clear();s.panel.effects.clear();s.panel.wide_effects.clear();s.panel.fragments.clear();s.panel.wide_fragments.clear();
        std::cout<<"fixture: synthetic receiving plane; original craft mesh and hierarchy\n";
    }
    Renderer renderer(window,world,assets/"hud.bin");
    renderer.set_presentation({true,true,true,80,true});
    // Match the fixed-function picture on both backends when isolating coverage.
    const bool plain=argc==6 && std::string(argv[5])=="plain";
    renderer.set_graphics(plain?woj::display::AntiAliasing::off:woj::display::AntiAliasing::smaa,
        plain?woj::display::TextureFiltering::nearest:woj::display::TextureFiltering::trilinear,
        view_range(woj::display::Settings{}),woj::display::Haze::original,!plain,35);
    std::ostringstream state;s.report(state);
    std::cout<<"controlled placement original "<<original.x<<' '<<original.y<<' '<<original.z<<" player "<<focus.x<<' '<<focus.y<<' '<<focus.z<<" eye "<<eye.x<<' '<<eye.y<<' '<<eye.z<<'\n';
    auto frame=[&](const std::string& name){renderer.frame(s.scenario,s.flight,s.panel);renderer.capture(out/(name+".ppm"));const auto st=renderer.shadow_stats();std::cout<<name<<" casters "<<st.casters<<" receivers "<<st.receivers<<" triangles "<<st.triangles<<" draws "<<st.draws<<'\n';};
    woj::display::Settings cfg;cfg.shadows=0;renderer.set_shadows(cfg);frame("off");
    renderer.toggle_shadows();frame("lazy-on");renderer.toggle_shadows();frame("lazy-off");
    cfg.shadows=5;renderer.set_shadows(cfg);frame("hard");
    renderer.toggle_shadows();frame("toggle-off");renderer.toggle_shadows();frame("toggle-on");
    cfg.shadow_softness=6;renderer.set_shadows(cfg);frame("soft");
    // Turn the player's actual model (including articulated vehicles) under a
    // fixed camera. Simulation state is never advanced to make these captures.
    cfg.shadow_softness=0;renderer.set_shadows(cfg);
    const auto yaw=s.flight.yaw;const auto heading=s.flight.raptor.heading;const auto basis=s.flight.corsair.basis;
    s.flight.yaw+=.8;s.flight.raptor.heading+=8000;
    s.flight.corsair.basis=steering::heading_matrix(load_steering_tables(assets/"steering.bin"),8000);
    frame("turned");s.flight.yaw=yaw;s.flight.raptor.heading=heading;s.flight.corsair.basis=basis;
    const auto& player=s.scenario.actors.at(s.scenario.player_id);
    const auto fragments=world.fragments.find(player.model);
    if(fragments!=world.fragments.end() && !fragments->second.empty()) {
        auto saved=s.panel.fragments;s.panel.fragments.clear();
        int n=0;for(const auto& [key,geometry]:fragments->second) {
            if(geometry.mesh.vertices.empty())continue;
            Fragment f;f.model=player.model;f.key=key;f.position={int(focus.x)+6000+n*1500,int(focus.y)+1000,int(focus.z)+6000};
            s.panel.fragments.push_back(f);if(++n==4)break;
        }
        cfg.shadows=4;renderer.set_shadows(cfg);frame("debris-4");cfg.shadows=5;renderer.set_shadows(cfg);frame("debris-5");
        s.panel.fragments=std::move(saved);
    }
    std::ostringstream after;s.report(after);
    if(state.str()!=after.str())throw std::runtime_error("rendering changed the reported simulation state");
    if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("GL error after GP2 shadow scene");
    std::cout<<"render state unchanged\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
