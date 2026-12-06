#include "session.hpp"
#include <iostream>
#include <set>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc<3)return 2;SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO);auto* window=SDL_CreateWindow("Private placed turret check",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);SDL_GL_CreateContext(window);
 const auto output=std::filesystem::path(argv[1]);std::filesystem::create_directories(output);std::set<int> seen;
 for(int arg=2;arg<argc;++arg){
  const auto assets=std::filesystem::path(argv[arg]);auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);s.field(0);const auto view=s.scenario.scriptedView();s.scenario.cinematic=true;s.flight.yaw=s.flight.pitch=s.flight.roll=0;
  std::vector<MissionActor> examples;for(const auto&a:s.scenario.actors)if(a.actor_class==5 && placed_turret_supported(placed_turret_row(a.steering.type)) && seen.insert(a.hierarchy).second)examples.push_back(a);
  for(auto&a:s.scenario.actors){a.model=a.hierarchy=a.shape_tree=0;}for(auto&r:world.regions){r.geometry={};r.force_field={};r.replacements.clear();}s.scenario.civilians.slots.clear();s.panel.effects.clear();s.panel.explosions.clear();s.panel.radio.clear();s.panel.screen=Screen::flight;
  Renderer renderer(window,world,assets/"hud.bin");auto frame=[&]{renderer.frame(s.scenario,s.flight,s.panel);std::vector<unsigned char> p(640*480*3);glReadPixels(0,0,640,480,GL_RGB,GL_UNSIGNED_BYTE,p.data());return p;};auto changed=[](const auto&a,const auto&b){unsigned n=0;for(size_t i=0;i<a.size();i+=3)n+=a[i]!=b[i]||a[i+1]!=b[i+1]||a[i+2]!=b[i+2];return n;};for(int n=0;n<4;++n)frame();auto tables=load_steering_tables(assets/"steering.bin");s.scenario.actors.emplace_back();auto& a=s.scenario.actors.back();
  for(const auto& example:examples){
   a={};const auto empty=frame();a=example;a.id=s.scenario.actors.size()-1;a.active=true;a.hull=a.max_hull;a.radius=10000;
   const auto b=view?view->basis:steering::Matrix{16384,0,0,0,16384,0,0,0,16384};auto eye=view?view->eye:s.flight.position;if(!view)eye.y+=646;const int depth=18000;a.position={eye.x+b[6]*depth/16384.,eye.y+b[7]*depth/16384.-1000,eye.z+b[8]*depth/16384.};a.yaw=24576*6.283185307179586/65536.;
   auto& state=a.ground_turret[0];state={};state.initialized=true;state.yaw=0;state.pitch=0;state.last=s.scenario.source_clock();const auto neutral=frame();state.yaw=6000;state.pitch=-5000;const auto aimed=frame();const unsigned visible=changed(aimed,empty),pose=changed(aimed,neutral);if(visible<100||(placed_turret_rotating(placed_turret_row(a.steering.type))?pose<20:pose!=0)){std::cerr<<"raw "<<a.steering.type<<" visible "<<visible<<" pose "<<pose<<" tree "<<a.shape_tree<<" hierarchy "<<a.hierarchy<<"\n";for(auto b:world.shape_trees[a.shape_tree])std::cerr<<b.node<<' '<<b.shape<<' '<<b.transform<<" model "<<world.models.count(b.shape)<<"\n";renderer.capture(output/("failed"+std::to_string(a.steering.type)+"-hrc"+std::to_string(a.hierarchy)+".ppm"));}if(visible<100||(placed_turret_rotating(placed_turret_row(a.steering.type))?pose<20:pose!=0))throw std::runtime_error("Invisible or fixed placed turret "+std::to_string(a.steering.type));if(aimed!=frame())throw std::runtime_error("Redraw changed turret pose");
   if(placed_turret_row(a.steering.type)==15){a.presentation_model=0;const auto original=frame();a.presentation_model=3930;const auto alternate=frame();const auto pixels=changed(original,alternate);if(pixels<50)throw std::runtime_error("Bunker alternate base invisible");if(alternate!=frame())throw std::runtime_error("Alternate base redraw changed");renderer.capture(output/"bunker-alternate.ppm");std::cout<<"bunker_base3930_pixels "<<pixels<<'\n';}
   renderer.capture(output/("type"+std::to_string(a.steering.type)+"-hrc"+std::to_string(a.hierarchy)+".ppm"));std::cout<<"raw "<<a.steering.type<<" model "<<a.model<<" visible_pixels "<<visible<<" pose_pixels "<<pose<<'\n';
  }
 }
 if(seen.size()<13)throw std::runtime_error("Incomplete placed turret render coverage");
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
