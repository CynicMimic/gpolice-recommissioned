#include "session.hpp"
#include "smoke_effects.hpp"
#include "missile_trail.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) try {
 if(argc!=3)return 2;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* window=SDL_CreateWindow("Private smoke check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);SDL_GL_CreateContext(window);
 const auto assets=std::filesystem::path(argv[1]),output=std::filesystem::path(argv[2]);std::filesystem::create_directories(output);
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
 for(int n=0;n<700;++n)s.field(0);const auto view=s.scenario.scriptedView();
 if(!view){s.scenario.cinematic=true;s.flight.yaw=s.flight.pitch=s.flight.roll=0;}
 for(auto& a:s.scenario.actors)a.model=0;for(auto& r:world.regions){r.geometry={};r.force_field={};r.replacements.clear();}
 s.scenario.civilians.slots.clear();s.panel.effects.clear();s.panel.explosions.clear();s.panel.radio.clear();s.panel.screen=Screen::flight;s.flight.projectiles.clear();
 Renderer renderer(window,world,assets/"hud.bin");auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> pixels(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());return pixels;};
 const auto b=view?view->basis:steering::Matrix{16384,0,0,0,16384,0,0,0,16384};auto eye=view?view->eye:s.flight.position;if(!view)eye.y+=646;
 const Vec3 p={eye.x+b[6]*18000./16384,eye.y+b[7]*18000./16384,eye.z+b[8]*18000./16384};
 const Vec3 previous={p.x-b[0]*4000./16384,p.y-b[1]*4000./16384,p.z-b[2]*4000./16384};
 const auto tables=load_steering_tables(assets/"steering.bin");const bool space=!world.sky.stars.empty();
 auto changed=[](const auto& a,const auto& b){unsigned n=0;for(size_t i=0;i<a.size();i+=3)n+=a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2];return n;};
 for(int k=0;k<4;++k)frame();
 const unsigned start=s.panel.elapsed_fields,now=pal_clock(start);
 for(int kind:{0,1,3,7,11,12,13,15,18}) {
  s.panel.effects.clear();unsigned seed=17;auto random=[&]{seed=seed*12345u+1u;return seed&32767;};
  if(kind==0)type7_contact_effects(s.panel.effects,p,b,b,now,tables,space,random);
  else missile_trail_effects(s.panel.effects,kind,p,previous,{},1000,50000,now,tables);
  auto original=s.panel.effects;if(original.empty())throw std::runtime_error("No smoke descriptors");
  bool available=true;for(const auto& e:original){available&=world.models.count(e.model)!=0;for(int f:e.frames)available&=world.models.count(f)!=0;}
  if(!available){std::cout<<"unavailable_in_asset_family "<<kind<<'\n';continue;}
  for(unsigned fields:{5u,15u,30u}) {
   if(kind==3 && fields==30)continue;
   s.panel.elapsed_fields=start+fields;s.panel.effects.clear();auto empty=frame();s.panel.effects=original;update_mesh_effects(s.panel.effects,pal_clock(s.panel.elapsed_fields),&tables);
   auto visible=frame();const auto pixels=changed(empty,visible);if(pixels<10)throw std::runtime_error("Invisible smoke kind "+std::to_string(kind));
   renderer.capture(output/(std::to_string(kind)+"-"+std::to_string(fields)+".ppm"));
   const auto repeat=changed(visible,frame());if(repeat>(space?16u:0u))throw std::runtime_error("Nonrepeatable smoke");
   if(view){s.flight.yaw+=.5;s.flight.pitch+=.5;if(changed(frame(),visible)>(space?16u:0u))throw std::runtime_error("Unrelated attitude changes smoke");}
   std::cout<<"kind "<<kind<<" fields "<<fields<<" layers "<<original.size()<<" visible_pixels "<<pixels<<" repeat_background_pixels "<<repeat<<'\n';
  }
  update_mesh_effects(s.panel.effects,now+6000,&tables);if(!s.panel.effects.empty())throw std::runtime_error("Smoke did not expire");
 }
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
