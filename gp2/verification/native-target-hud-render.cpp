#include "session.hpp"
#include "hud-presentation.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv)try{
 const auto presentation = fixture_hud_presentation(argc, argv);
 if(argc!=3 && argc!=4)return 2;const bool check_lock=argc==4;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* window=SDL_CreateWindow("Private acquisition HUD",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);if(!window || !SDL_GL_CreateContext(window))throw std::runtime_error(SDL_GetError());
 const std::filesystem::path assets=argv[1],out=argv[2];std::filesystem::create_directories(out);
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
 s.scenario.cinematic=false;for(auto& a:s.scenario.actors)a.active=false;s.scenario.civilians.slots.clear();
 for(auto& region:world.regions){region.geometry={};region.force_field={};region.replacements.clear();}
 s.panel.screen=Screen::flight;s.panel.radio.clear();s.panel.effects.clear();s.panel.explosions.clear();
 const bool space=!world.sky.stars.empty();s.flight.spawn({},0);s.flight.set_vehicle(space?953:3038);s.flight.inventory.secondary=space?1:2;s.flight.inventory.slots[s.flight.inventory.secondary]=50;
 const auto tables=load_steering_tables(assets/"steering.bin");FlightWorld w;w.space=space;w.math_tables=&tables;w.targets.push_back({7,{space?20000.:10000.,646,space?100000.:50000.},1000,true});
 Renderer renderer(window,world,assets/"hud.bin");
 renderer.set_presentation(presentation);
 auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> pixels(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());return pixels;};
 auto changed=[](const auto&a,const auto&b){int n=0;for(size_t i=0;i<a.size();i+=3)n+=a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2];return n;};
 int lock_field=-1;for(int f=0;f<85;++f){s.flight.position={};s.flight.velocity={};s.flight.yaw=s.flight.pitch=s.flight.roll=0;s.flight.corsair.basis={16384,0,0,0,16384,0,0,0,16384};s.flight.step(.02,{},w);s.flight.position={};s.flight.yaw=s.flight.pitch=s.flight.roll=0;
 if(s.flight.aimed_actor>=0 && lock_field<0)lock_field=f;const int age=f-lock_field;
 if(check_lock){if(lock_field<0 || (age!=0&&age!=1&&age!=4&&age!=8&&age!=12&&age!=14&&age!=20))continue;}
 else if(f!=0&&f!=12&&f!=25&&f!=40&&f!=65)continue;
 const int acquired=s.flight.acquisition.current;const int pending=s.flight.acquisition.pending;if(check_lock)s.flight.acquisition.current=-1;s.flight.acquisition.pending=-1;frame();const auto empty=frame();s.flight.acquisition.pending=pending;s.flight.acquisition.current=acquired;const auto visible=frame();const int difference=changed(empty,visible);
 if(check_lock && age>0 && difference<15)throw std::runtime_error("Missing post-lock marker pixels");if(!check_lock && pending>=0&&difference<15)throw std::runtime_error("Missing acquisition primitive pixels");if(!check_lock && pending<0&&difference>16)throw std::runtime_error("HUD survives completed acquisition");
 renderer.capture(out/(std::to_string(f)+".ppm"));const int repeat=changed(visible,frame());if(repeat>16)throw std::runtime_error("Rendering advances acquisition animation");
 std::cout<<"field "<<f<<" lock_age "<<s.flight.acquisition.lock_age<<" pending "<<pending<<" acquired "<<s.flight.aimed_actor<<" reticle "<<s.flight.acquisition.x<<' '<<s.flight.acquisition.y<<" HUD_pixels "<<difference<<" repeated_frame_pixels "<<repeat<<'\n';}
 std::cout<<"PASS bounded "<<(space?"orbital":"urban")<<(check_lock?" post-lock HUD render\n":" acquisition HUD render\n");return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
