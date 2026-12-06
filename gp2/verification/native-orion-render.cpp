#include "session.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) try {
 if(argc!=3)return 2;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* window=SDL_CreateWindow("Private Orion destruction check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);SDL_GL_CreateContext(window);
 const auto assets=std::filesystem::path(argv[1]),output=std::filesystem::path(argv[2]);std::filesystem::create_directories(output);
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
 for(int n=0;n<700;++n)s.field(0);const auto view=s.scenario.scriptedView();if(!view)throw std::runtime_error("Expected movie camera");
 for(auto& a:s.scenario.actors)a.model=0;for(auto& r:world.regions){r.geometry={};r.force_field={};r.replacements.clear();}
 s.scenario.civilians.slots.clear();s.panel.effects.clear();s.panel.explosions.clear();s.panel.radio.clear();s.panel.screen=Screen::flight;s.flight.projectiles.clear();
 const auto b=view->basis;auto eye=view->eye;const Vec3 p={eye.x+b[6]*18000./16384,eye.y+b[7]*18000./16384,eye.z+b[8]*18000./16384};
 auto& actor=s.scenario.actors.at(1);actor.model=1;actor.position=p;actor.steering.type=132;actor.radius=3500;actor.active=false;actor.destroyed=false;actor.death_until=0;
 s.field(0);s.panel.effects.clear();s.panel.explosions.clear();actor.destroyed=true;s.field(0);actor.model=0;
 if(!s.panel.explosions.empty())throw std::runtime_error("Orion still has the generic radius-scaled blast");
 if(s.panel.effects.size()!=30)throw std::runtime_error("Expected 11 sparks, 10 smoke planes, 2 spinning sheets and 7 secondary layers; got "+std::to_string(s.panel.effects.size()));
 unsigned fires=0,smoke=0;for(const auto&e:s.panel.effects){fires+=e.model==4942;smoke+=e.model==5091;}
 if(fires!=5||smoke!=10)throw std::runtime_error("Missing source destruction layers");
 Renderer renderer(window,world,assets/"hud.bin");auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> pixels(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());return pixels;};
 auto changed=[](const auto&a,const auto&b){unsigned n=0;for(size_t i=0;i<a.size();i+=3)n+=a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2];return n;};
 const auto tables=load_steering_tables(assets/"steering.bin");const unsigned start=s.panel.elapsed_fields;const auto original=s.panel.effects;
 for(unsigned fields:{5u,15u,30u,60u}) {
  s.panel.elapsed_fields=start+fields;s.panel.effects.clear();auto empty=frame();s.panel.effects=original;update_mesh_effects(s.panel.effects,pal_clock(s.panel.elapsed_fields),&tables);
  auto visible=frame();const auto pixels=changed(empty,visible);if(pixels<10)throw std::runtime_error("Invisible Orion destruction");
  renderer.capture(output/(std::to_string(fields)+".ppm"));s.flight.yaw+=1;if(frame()!=visible)throw std::runtime_error("Destruction depends on unrelated player attitude");
  std::cout<<"fields "<<fields<<" active_layers "<<s.panel.effects.size()<<" visible_pixels "<<pixels<<'\n';
 }
 update_mesh_effects(s.panel.effects,pal_clock(start)+2000,&tables);if(!s.panel.effects.empty())throw std::runtime_error("Destruction does not expire");
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
