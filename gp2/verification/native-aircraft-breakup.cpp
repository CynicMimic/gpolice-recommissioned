#include "session.hpp"
#include "effect_visibility.hpp"
#include "player_view.hpp"
#include "flight_geometry.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try{
 SDL_Init(SDL_INIT_AUDIO);int tested=0;
 for(int arg=1;arg<argc;++arg){auto path=std::filesystem::path(argv[arg]);auto world=load_world(path/"world.bin");
 for(int role:{14,15})for(bool visible:{false,true}){
  MissionAudio audio(path/"audio");Session s(world,path,audio,false);for(int n=0;n<700;++n)s.field(0);
  const auto view=s.scenario.scriptedView();if(!view)throw std::runtime_error("Expected movie view");
  auto found=std::find_if(s.scenario.actors.begin(),s.scenario.actors.end(),[&](const auto&a){return (a.actor_class==1 || a.actor_class==3) && a.id!=s.scenario.player_id && a.steering.type!=132 && aircraft_role(a,s.scenario.player_id)==role && world.fragments.count(a.model);});
  if(found==s.scenario.actors.end())continue;
  const auto model=found->model;int expected=0;for(auto&[key,part]:world.fragments.at(model))expected+=key>=65536;
  const bool space=!world.sky.stars.empty();const auto id=found->id;for(auto&a:s.scenario.actors)a.model=0;auto&a=s.scenario.actors[id];a.model=model;
  const double distance=visible?20000:-300000;a.position={view->eye.x+view->basis[6]*distance/16384,view->eye.y+view->basis[7]*distance/16384,view->eye.z+view->basis[8]*distance/16384};
  a.active=false;a.destroyed=false;a.death_until=0;a.steering.orientation={16384,0,0,0,16384,0,0,0,16384};a.steering.motion.velocity={};s.field(0);
  s.panel.fragments.clear();s.panel.effects.clear();s.panel.lights.clear();s.panel.explosions.clear();s.panel.destruction_flash={};s.panel.camera_shake={};
  a.destroyed=true;s.field(0);a.model=0;
  for(const auto& fragment:s.panel.fragments)if(fragment.space!=space || (space && fragment.spin.gravity))throw std::runtime_error("Wrong orbital fragment motion mode");
  if(int(s.panel.fragments.size())!=(visible?expected:0))throw std::runtime_error("Incorrect ordinary aircraft primary chunks");
  if((s.panel.destruction_flash.start>=0)!=(visible && role!=15))throw std::runtime_error("Wrong role-specific white flash");
  if(s.panel.camera_shake.active!=visible)throw std::runtime_error("Wrong preceding-view shake gate");
  const int initial_amplitude=s.panel.camera_shake.amplitude;int lights=0,polygons=0;
  for(int n=0;n<260;++n){std::vector<int> due;for(const auto& f:s.panel.fragments)if(f.primary && f.deadline<=int(pal_clock(s.panel.elapsed_fields+1)))due.push_back(f.deadline);s.field(0);for(int deadline:due){if(std::none_of(s.panel.lights.begin(),s.panel.lights.end(),[&](const auto&l){return l.start==unsigned(deadline)&&l.duration==1200;}))throw std::runtime_error("Missing recursive aircraft light");++lights;}polygons=std::max(polygons,int(std::count_if(s.panel.fragments.begin(),s.panel.fragments.end(),[](const auto&f){return !f.primary;})));}
  if(lights!=(visible?expected:0)||!s.panel.fragments.empty())throw std::runtime_error("Aircraft chunks did not split and expire");
  std::cout<<"aircraft "<<id<<" model "<<model<<" space "<<space<<" role "<<role<<" visible "<<visible<<" chunks "<<(visible?expected:0)<<" lights "<<lights<<" polygons "<<polygons<<" shake "<<initial_amplitude<<'\n';++tested;
 }}
 if(tested<4)throw std::runtime_error("Both authored aircraft roles were not tested");return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
