#include "session.hpp"
#include "laser_effects.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) try {
 if(argc!=3)return 2;
 SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* window=SDL_CreateWindow("Private cannon effect check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
 auto context=SDL_GL_CreateContext(window);
 auto assets=std::filesystem::path(argv[1]);auto output=std::filesystem::path(argv[2]);std::filesystem::create_directories(output);
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session session(world,assets,audio,false);
 for(int n=0;n<700;++n)session.field(0);
 auto view=session.scenario.scriptedView();if(!view)throw std::runtime_error("Expected scripted movie view");
 for(auto& actor:session.scenario.actors)actor.model=0;session.scenario.civilians.slots.clear();
 for(auto& region:world.regions){region.geometry={};region.force_field={};region.replacements.clear();}
 session.panel.radio.clear();session.panel.screen=Screen::flight;
 Renderer renderer(window,world,assets/"hud.bin");
 auto snapshot=[&]{renderer.frame(session.scenario,session.flight,session.panel);std::vector<unsigned char> pixels(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());return pixels;};
 auto empty=snapshot();const auto b=view->basis;const auto eye=view->eye;
 FlightImpact impact;impact.weapon=FlightWeapon::missile;impact.type=6;impact.actor_id=-1;impact.age_clock=1000;
 impact.position={eye.x+b[6]*18000./16384,eye.y+b[7]*18000./16384,eye.z+b[8]*18000./16384};
 impact.normal={-b[6]/16384.,-b[7]/16384.,-b[8]/16384.};
 const steering::Matrix identity{16384,0,0,0,16384,0,0,0,16384};
 const auto tables=load_steering_tables(assets/"steering.bin");
 for(int kind:{0,1,2,3}) {
  session.panel.effects.clear();impact.weapon=FlightWeapon::laser;
  impact.type=kind<2?10:16;impact.actor_id=kind%2?7:-1;
  const auto start=session.panel.elapsed_fields;const unsigned now=pal_clock(start);
  unsigned random=17;auto rng=[&]{random=random*12345u+1u;return random&32767;};
  laser_contact_effects(session.panel.effects,impact,now,true,identity,rng,&tables);
  const auto count=session.panel.effects.size();if(!count)throw std::runtime_error("Missing explosive layers");
  for(int fields:{5,10,12}) {
   session.panel.elapsed_fields=start+fields;update_mesh_effects(session.panel.effects,pal_clock(session.panel.elapsed_fields),&tables);
   const auto active=session.panel.effects;session.panel.effects.clear();empty=snapshot();session.panel.effects=active;
   auto pixels=snapshot();renderer.capture(output/(std::to_string(kind)+"-"+std::to_string(fields)+".ppm"));
   unsigned changed=0;for(size_t i=0;i<pixels.size();i+=3)changed+=pixels[i]!=empty[i]||pixels[i+1]!=empty[i+1]||pixels[i+2]!=empty[i+2];
   if(changed<20)throw std::runtime_error("Invisible explosive layers");
   session.flight.yaw+=1;session.flight.pitch+=.5;session.flight.roll+=1;
   if(pixels!=snapshot())throw std::runtime_error("Explosion depends on unrelated player attitude");
   std::cout<<"kind "<<kind<<" fields "<<fields<<" initial_layers "<<count<<" visible_pixels "<<changed<<'\n';
  }
  update_mesh_effects(session.panel.effects,now+2000);if(!session.panel.effects.empty())throw std::runtime_error("Effects did not expire");
 }
 return 0;
} catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
