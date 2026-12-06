#include "session.hpp"
#include "attached_effects.hpp"
#include <iostream>
#include <cmath>
using namespace woj::mission;
int main(int argc,char**argv) try {
 if(argc!=3)return 2;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* window=SDL_CreateWindow("Private moving-target EPP check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);SDL_GL_CreateContext(window);
 const auto assets=std::filesystem::path(argv[1]),output=std::filesystem::path(argv[2]);std::filesystem::create_directories(output);
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
 for(int n=0;n<700;++n)s.field(0);const auto view=s.scenario.scriptedView();if(!view)throw std::runtime_error("Expected movie camera");
 for(auto& a:s.scenario.actors)a.model=0;for(auto& r:world.regions){r.geometry={};r.force_field={};r.replacements.clear();}
 s.scenario.civilians.slots.clear();s.panel.effects.clear();s.panel.explosions.clear();s.panel.radio.clear();s.panel.screen=Screen::flight;s.flight.projectiles.clear();
 Renderer renderer(window,world,assets/"hud.bin");auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> pixels(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());return pixels;};
 const auto b=view->basis;auto eye=view->eye;const Vec3 p={eye.x+b[6]*18000./16384,eye.y+b[7]*18000./16384,eye.z+b[8]*18000./16384};
 const auto tables=load_steering_tables(assets/"steering.bin");
 auto changed=[](const auto& a,const auto& b){unsigned n=0;for(size_t i=0;i<a.size();i+=3)n+=a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2];return n;};
 const unsigned start=s.panel.elapsed_fields,now=pal_clock(start);unsigned seed=17;
 for(bool super:{false,true}) {
 s.panel.effects.clear();seed=17;
 epp_orbit_effects(s.panel.effects,7,p,3500,now,[&]{seed=seed*12345u+1u;return seed&32767;},super);
 if(s.panel.effects.size()!=4)throw std::runtime_error("Missing orbit layers");
 for(unsigned fields:{5u,15u,30u,60u,100u}) {
  const Vec3 target={p.x+b[0]*double(fields)*50/16384,p.y+b[1]*double(fields)*50/16384,p.z+b[2]*double(fields)*50/16384};
  s.panel.elapsed_fields=start+fields;update_mesh_effects(s.panel.effects,pal_clock(s.panel.elapsed_fields),&tables);
  for(auto& e:s.panel.effects)advance_attached_effect(e,pal_clock(s.panel.elapsed_fields),target,true,tables);
  const auto active=s.panel.effects;s.panel.effects.clear();auto empty=frame();s.panel.effects=active;auto visible=frame();const auto pixels=changed(empty,visible);
  if(pixels<10)throw std::runtime_error("Invisible attached effects");renderer.capture(output/(std::string(super?"super-":"ordinary-")+std::to_string(fields)+".ppm"));
  s.flight.yaw+=1;s.flight.roll+=1;if(frame()!=visible)throw std::runtime_error("Orbit depends on unrelated player attitude");
  for(const auto&e:active){const double dx=e.origin.x-target.x,dy=e.origin.y-target.y,dz=e.origin.z-target.z;const auto distance=std::sqrt(dx*dx+dy*dy+dz*dz);if(distance<(super?855:3480)||distance>(super?895:3520))throw std::runtime_error("Orbit no longer follows moving centre");}
  std::cout<<(super?"super ":"ordinary ")<<"fields "<<fields<<" orbit_layers "<<active.size()<<" visible_pixels "<<pixels<<'\n';
 }
 update_mesh_effects(s.panel.effects,now+3000,&tables);if(s.panel.effects.size()!=4)throw std::runtime_error("Orbit expires before source deadline");
 update_mesh_effects(s.panel.effects,now+3001,&tables);if(!s.panel.effects.empty())throw std::runtime_error("Orbit survives source deadline");
 }
 // Keep the scripted eye fixed for classification and inject a target on
 // either side of it. Hidden intervals preserve angles but follow translation.
 s.panel.elapsed_fields=start;
 auto& parent=s.scenario.actors.at(1);parent.active=true;parent.destroyed=false;parent.model=4978;
 s.panel.effects.clear();seed=17;
 epp_orbit_effects(s.panel.effects,parent.id,p,3500,now,[&]{seed=seed*12345u+1u;return seed&32767;});
 for(bool visible:{false,true,false,true}) {
  const auto v=s.scenario.scriptedView().value();
  const int depth=visible?30000:-60000;
  parent.position={v.eye.x+v.basis[6]*double(depth)/16384,
                   v.eye.y+v.basis[7]*double(depth)/16384,
                   v.eye.z+v.basis[8]*double(depth)/16384};
  const auto before=s.panel.effects.front().orbit_angles;
  s.field(0);
  const auto& effect=s.panel.effects.front();
  if(effect.orbit_actor!=parent.id ||
     (effect.orbit_angles!=before)!=visible)throw std::runtime_error("Parent drawable visibility did not gate orbit");
  if(!visible && (effect.origin.x!=parent.position.x || effect.origin.y!=parent.position.y ||
                  effect.origin.z!=parent.position.z))throw std::runtime_error("Hidden orbit failed to follow parent");
 }
 std::cout<<"four Session parent visibility transitions passed\n";
 // The Session owner removes effects whose referenced actor has gone away.
 s.panel.effects.clear();seed=17;epp_orbit_effects(s.panel.effects,99999,p,3500,pal_clock(s.panel.elapsed_fields),[&]{seed=seed*12345u+1u;return seed&32767;});
 s.field(0);if(std::any_of(s.panel.effects.begin(),s.panel.effects.end(),[](const MeshEffect&e){return e.orbit_actor==99999;}))throw std::runtime_error("Dangling orbit target survived");
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
