#include "session.hpp"
#include <iostream>
#include <set>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc<3)return 2;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);
 auto* window=SDL_CreateWindow("Private ground turret check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);SDL_GL_CreateContext(window);
 const auto output=std::filesystem::path(argv[1]);std::filesystem::create_directories(output);std::set<int> seen;
 for(int arg=2;arg<argc;++arg){
  const auto assets=std::filesystem::path(argv[arg]);auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
  s.field(0);const auto view=s.scenario.scriptedView();s.scenario.cinematic=true;s.flight.yaw=s.flight.pitch=s.flight.roll=0;
  std::vector<MissionActor> examples;for(const auto&a:s.scenario.actors)if(a.actor_class==4 && ground_turrets(a.steering.type,a.steering.profile_flags)[0].row && seen.insert(a.steering.type).second)examples.push_back(a);
  for(auto&a:s.scenario.actors)a.model=0;for(auto&r:world.regions){r.geometry={};r.force_field={};r.replacements.clear();}
  s.scenario.civilians.slots.clear();s.panel.effects.clear();s.panel.explosions.clear();s.panel.radio.clear();s.panel.screen=Screen::flight;
  Renderer renderer(window,world,assets/"hud.bin");auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> pixels(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());return pixels;};
  auto changed=[](const auto&a,const auto&b){unsigned n=0;for(size_t i=0;i<a.size();i+=3)n+=a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2];return n;};
  for(int warm=0;warm<4;++warm)frame();auto tables=load_steering_tables(assets/"steering.bin");
  s.scenario.actors.emplace_back();auto& actor=s.scenario.actors.back();
  for(const auto& example:examples){
   actor=example;actor.id=s.scenario.actors.size()-1;actor.active=true;actor.hull=actor.max_hull;actor.radius=10000;actor.ground_motion_active=true;actor.steering.active=true;
   const auto b=view?view->basis:steering::Matrix{16384,0,0,0,16384,0,0,0,16384};auto eye=view?view->eye:s.flight.position;if(!view)eye.y+=646;const int depth=example.steering.type==239?40000:16000;actor.position={eye.x+b[6]*depth/16384.,eye.y+b[7]*depth/16384.-1500,eye.z+b[8]*depth/16384.};
   const auto local=steering::euler(tables,0,-3500,24576);for(int r=0;r<3;++r)for(int c=0;c<3;++c){int sum=0;for(int k=0;k<3;++k)sum+=int(local[3*r+k])*b[3*k+c];actor.steering.orientation[3*r+c]=sum>>14;}actor.yaw=24576*6.283185307179586/65536.;
   for(auto& state:actor.ground_turret){state={};state.yaw=3000;state.pitch=-1500;state.body_pitch=-1500;state.last=21;}
   const auto body=frame();const auto specs=ground_turrets(actor.steering.type,actor.steering.profile_flags);
   for(int child=0;child<2;++child)if(specs[child].row){
    actor.ground_turret[child].initialized=true;const auto shown=frame();const unsigned pixels=changed(shown,body);if(pixels<10){std::cerr<<"hierarchy "<<specs[child].hierarchy<<" present "<<world.hierarchies.count(specs[child].hierarchy)<<" tree "<<specs[child].tree<<" present "<<world.shape_trees.count(specs[child].tree)<<"\n";if(world.shape_trees.count(specs[child].tree))for(auto binding:world.shape_trees.at(specs[child].tree))std::cerr<<"binding "<<binding.node<<' '<<binding.shape<<' '<<binding.transform<<" model "<<world.models.count(binding.shape)<<"\n";renderer.capture(output/("invisible-type"+std::to_string(actor.steering.type)+".ppm"));}if(pixels<10)throw std::runtime_error("Child turret invisible for type"+std::to_string(actor.steering.type));
    renderer.capture(output/("type"+std::to_string(actor.steering.type)+"-child"+std::to_string(child)+".ppm"));
    std::cout<<"type "<<actor.steering.type<<" child "<<child<<" row "<<specs[child].row<<" child_pixels "<<pixels<<'\n';actor.ground_turret[child].initialized=false;
   }
  }
 }
 if(seen.size()<8)throw std::runtime_error("Incomplete child family render coverage");
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
