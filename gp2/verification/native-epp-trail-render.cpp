#include "session.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) try {
 if(argc!=3)return 2;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* window=SDL_CreateWindow("Private EPP trail check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);SDL_GL_CreateContext(window);
 const auto assets=std::filesystem::path(argv[1]),output=std::filesystem::path(argv[2]);std::filesystem::create_directories(output);
 auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
 for(int n=0;n<700;++n)s.field(0);const auto view=s.scenario.scriptedView();
 if(!view){s.scenario.cinematic=true;s.flight.yaw=s.flight.pitch=s.flight.roll=0;}
 for(auto& a:s.scenario.actors)a.model=0;for(auto& r:world.regions){r.geometry={};r.force_field={};r.replacements.clear();}
 s.scenario.civilians.slots.clear();s.panel.effects.clear();s.panel.explosions.clear();s.panel.radio.clear();s.panel.screen=Screen::flight;
 Renderer renderer(window,world,assets/"hud.bin");auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> pixels(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());return pixels;};
 const auto b=view?view->basis:steering::Matrix{16384,0,0,0,16384,0,0,0,16384};auto eye=view?view->eye:s.flight.position;if(!view)eye.y+=646;const Vec3 p={eye.x+b[6]*18000./16384,eye.y+b[7]*18000./16384,eye.z+b[8]*18000./16384};
 auto changed=[](const auto& a,const auto& b){unsigned n=0;for(size_t i=0;i<a.size();i+=3)n+=a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2];return n;};
 auto empty=frame();FlightProjectile shot;shot.weapon=FlightWeapon::epp;shot.position=p;shot.velocity={1000,2000,3000};s.flight.projectiles.push_back(shot);
 auto primary=frame();renderer.capture(output/"primary.ppm");const auto pixels=changed(primary,empty);if(pixels<100)throw std::runtime_error("EPP primary sheet invisible");
 s.flight.projectiles[0].velocity={-3000,6000,-9000};if(view){s.flight.yaw+=1;s.flight.pitch+=.5;s.flight.roll+=1;}
 if(primary!=frame())throw std::runtime_error("EPP billboard depends on flight attitude or velocity");
 s.flight.projectiles.clear();epp_trail_effects(s.panel.effects,p,{300,-100,500},0,pal_clock(s.panel.elapsed_fields),s.panel.effect_random);
 for(int n=0;n<5;++n){++s.panel.elapsed_fields;update_mesh_effects(s.panel.effects,pal_clock(s.panel.elapsed_fields));}
 const auto trail=frame();renderer.capture(output/"trail-104ticks.ppm");s.panel.effects.clear();empty=frame();const auto trail_pixels=changed(trail,empty);if(trail_pixels<20)throw std::runtime_error("EPP maintenance trail invisible");
 std::cout<<"primary_pixels "<<pixels<<" trail_pixels "<<trail_pixels<<" velocity_changes 0 scripted_attitude_checked "<<bool(view)<<'\n';
 for(int type:{1,10,16}) {
  const int base=type==1?3087:3067;if(!world.models.count(base)){std::cout<<"super_type "<<type<<" unavailable_in_fixture_assets\n";continue;}
  epp_trail_effects(s.panel.effects,p,{300,-100,500},type,pal_clock(s.panel.elapsed_fields),s.panel.effect_random);
  if(s.panel.effects.size()!=2)throw std::runtime_error("Missing Super EPP layers");
  for(int n=0;n<5;++n){++s.panel.elapsed_fields;update_mesh_effects(s.panel.effects,pal_clock(s.panel.elapsed_fields));}
  auto special=frame();renderer.capture(output/("super-"+std::to_string(type)+"-104ticks.ppm"));
  s.panel.effects.clear();empty=frame();const auto count=changed(special,empty);if(count<20)throw std::runtime_error("Super EPP trail invisible");
  std::cout<<"super_type "<<type<<" pixels "<<count<<'\n';
 }
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
