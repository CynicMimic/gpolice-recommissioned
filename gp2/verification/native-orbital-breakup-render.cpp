#include "session.hpp"
#include "player_view.hpp"
#include "flight_geometry.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try{
 if(argc!=3)return 2;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);auto* window=SDL_CreateWindow("Private orbital breakup check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);SDL_GL_CreateContext(window);
 auto path=std::filesystem::path(argv[1]),out=std::filesystem::path(argv[2]);std::filesystem::create_directories(out);auto world=load_world(path/"world.bin");if(world.sky.stars.empty())throw std::runtime_error("Expected orbital scene");MissionAudio audio(path/"audio");Session s(world,path,audio,false);auto step=[&]{if(s.panel.screen==Screen::training){s.field(0);s.field(1);}s.field(0);};for(int n=0;n<120;++n)step();auto tables=load_steering_tables(path/"steering.bin");
 const auto scripted=s.scenario.scriptedView();const auto view=scene_view(s.flight,s.panel.external,scripted);const double angles=65536./6.283185307179586;const auto basis=scripted?scripted->basis:steering::body_matrix(tables,std::lround(-view.roll*angles),std::lround(-view.pitch*angles),std::lround(view.yaw*angles));
 auto it=std::find_if(s.scenario.actors.begin(),s.scenario.actors.end(),[&](const auto&a){return a.id!=s.scenario.player_id&&(a.actor_class==1||a.actor_class==3)&&world.fragments.count(a.model);});if(it==s.scenario.actors.end())throw std::runtime_error("No authored orbital aircraft chunks");auto saved=*it;int expected=0;for(const auto&[key,g]:world.fragments.at(saved.model))expected+=key>=65536;
 for(auto&a:s.scenario.actors)a.model=0;auto&a=s.scenario.actors[saved.id];a=saved;a.active=false;a.destroyed=false;a.death_until=0;a.steering.motion.velocity={};a.steering.orientation=basis;
 a.position={view.eye.x+basis[6]*50000./16384,view.eye.y+basis[7]*50000./16384,view.eye.z+basis[8]*50000./16384};step();s.panel.effects.clear();s.panel.fragments.clear();s.panel.lights.clear();s.panel.destruction_flash={};a.destroyed=true;step();a.model=0;
 if(int(s.panel.fragments.size())!=expected)throw std::runtime_error("Missing orbital primary chunks");for(const auto&f:s.panel.fragments)if(!f.space||f.spin.gravity)throw std::runtime_error("Orbital chunk has urban gravity");
 const auto role=aircraft_role(a,s.scenario.player_id);if((s.panel.destruction_flash.start>=0)!=(role!=15))throw std::runtime_error("Incorrect orbital role flash");s.panel.destruction_flash={};Renderer renderer(window,world,path/"hud.bin");
 auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> p(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,p.data());return p;};
 auto check=[&](const char* name){auto fragments=s.panel.fragments;s.panel.fragments.clear();auto empty=frame();s.panel.fragments=fragments;auto full=frame();unsigned pixels=0;for(size_t i=0;i<full.size();i+=3)pixels+=full[i]!=empty[i]||full[i+1]!=empty[i+1]||full[i+2]!=empty[i+2];if(pixels<10)throw std::runtime_error("Orbital debris not visibly rendered");renderer.capture(out/(std::string(name)+".ppm"));auto lights=s.panel.lights;s.panel.lights.clear();auto dark=frame();s.panel.lights=lights;unsigned lit=0;for(size_t i=0;i<full.size();i+=3)lit+=full[i]!=dark[i]||full[i+1]!=dark[i+1]||full[i+2]!=dark[i+2];std::cout<<name<<" fragments "<<fragments.size()<<" visible_pixels "<<pixels<<" lit_pixels "<<lit<<" lights "<<lights.size()<<'\n';};
 check("primary");bool split=false;int expiry=0;bool orbital_smoke=false;
 for(int n=0;n<260;++n){int due=0;for(const auto&f:s.panel.fragments)due+=f.primary&&f.deadline<=int(pal_clock(s.panel.elapsed_fields+1));expiry+=due;step();for(const auto&f:s.panel.fragments)if(f.spin.gravity)throw std::runtime_error("Recursive orbital debris acquired gravity");for(const auto&e:s.panel.effects)orbital_smoke|=e.model==4901;
 if(!split&&std::any_of(s.panel.fragments.begin(),s.panel.fragments.end(),[](const auto&f){return !f.primary;})){check("secondary");split=true;}}
 if(!split||expiry!=expected||!orbital_smoke||!s.panel.fragments.empty())throw std::runtime_error("Incomplete orbital recursive breakup");std::cout<<"actor "<<saved.id<<" model "<<saved.model<<" role "<<role<<" chunks "<<expected<<" expiry_lights "<<expiry<<" orbital_smoke "<<orbital_smoke<<'\n';return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
