#include "session.hpp"
#include <iostream>

using namespace woj::mission;

int main(int argc,char** argv) try {
    if(argc!=3)return 2;
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    auto window=SDL_CreateWindow("Private cockpit check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
    const std::filesystem::path assets=argv[1],out=argv[2];
    std::filesystem::create_directories(out);
    auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");
    Session s(world,assets,audio,false);Renderer renderer(window,world,assets/"hud.bin");
    for(int i=0;i<120;++i)s.field(s.panel.screen==Screen::training && i%2 ? 1 : 0);
    if(s.panel.screen!=Screen::flight)throw std::runtime_error("Mission did not enter flight");
    if(s.scenario.scriptedView())throw std::runtime_error("Direct mission start stayed on the fly-in camera");
    auto frame=[&] {
        renderer.frame(s.scenario,s.flight,s.panel);
        std::vector<unsigned char> pixels(640*480*3);
        glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());return pixels;
    };
    auto changed=[](const auto& a,const auto& b) {
        unsigned count=0;
        for(unsigned i=0;i<a.size();i+=3)count+=(a[i]!=b[i] || a[i+1]!=b[i+1] || a[i+2]!=b[i+2]);
        return count;
    };
    auto vehicle=s.flight.inventory.vehicle;
    const int shape=vehicle==PlayerVehicle::raptor?3494:vehicle==PlayerVehicle::rhino?3658:
                    vehicle==PlayerVehicle::corsair?3851:3044;
    auto& mesh=world.models.at(shape);
    const auto intact=frame();renderer.capture(out/"ordinary.ppm");
    auto vertices=std::move(mesh.vertices);mesh.vertices.clear();
    const auto empty=frame();renderer.capture(out/"without-cockpit.ppm");
    mesh.vertices=std::move(vertices);
    const auto shell=changed(intact,empty);
    const auto redraw=changed(intact,frame());
    if(shell<800 || redraw)throw std::runtime_error("Cockpit check: shape "+std::to_string(shape)+" pixels "+std::to_string(shell)+" redraw "+std::to_string(redraw)+" scripted "+std::to_string(bool(s.scenario.scriptedView())));
    s.panel.external=true;
    const auto external=frame();vertices=std::move(mesh.vertices);mesh.vertices.clear();
    if(changed(external,frame()))throw std::runtime_error("Cockpit appeared in external view");
    mesh.vertices=std::move(vertices);s.panel.external=false;
    auto& player=s.scenario.actors.at(s.scenario.player_id);
    player.hull=player.max_hull/4;s.flight.hull=25;
    auto& inv=s.flight.inventory;inv.slots[inv.primary]=19;s.flight.cannon_charge=19;
    const auto instruments=frame();renderer.capture(out/"depleted.ppm");
    const auto gauges=changed(intact,instruments);
    if(gauges<18 || changed(instruments,frame()))throw std::runtime_error("Hull/charge readouts missing or unstable");
    const int sight_x=s.flight.reticle_x,sight_y=s.flight.reticle_y;
    auto select=[&](int mode,bool has_shell,const char* name) {
        s.field(0);s.field(4);
        if(s.flight.view_mode!=mode || s.flight.cockpit_visible!=has_shell || s.panel.external!=(mode!=2))
            throw std::runtime_error("Wrong Select state");
        const auto image=frame();renderer.capture(out/(std::string(name)+".ppm"));
        auto vertices=std::move(mesh.vertices);mesh.vertices.clear();
        const auto diff=changed(image,frame());
        mesh.vertices=std::move(vertices);
        if(bool(diff)!=has_shell)throw std::runtime_error("Select state displayed wrong cockpit");
        if(mode==5) {
            const auto original=s.panel.radio;s.panel.radio="TEST OBSERVER HUD";
            if(changed(image,frame()))throw std::runtime_error("Fly-by showed the cockpit radio");
            s.panel.radio=original;
        }
        return image;
    };
    const auto bare=select(2,false,"bare");
    const auto flyby=select(5,false,"flyby");
    const auto chase=select(1,false,"chase");
    select(2,true,"restored");
    if(changed(bare,flyby)<1000 || changed(chase,flyby)<1000)
        throw std::runtime_error("Fly-by did not change the scene");
    std::cout<<s.mission_title()<<" shape "<<shape<<" cockpit "<<shell<<" pixels, hull/charge "<<gauges
             <<" pixels, selector "<<sight_x<<' '<<sight_y<<", all four Select views and redraw passed\n";
    return 0;
} catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
