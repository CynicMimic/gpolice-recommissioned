#include "session.hpp"
#include <algorithm>
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv)try{
 if(argc!=3)return 2;const int expected=std::stoi(argv[2]);SDL_Init(SDL_INIT_AUDIO);const std::filesystem::path assets=argv[1];auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);int end_field=0,exit_field=0;bool paused=false;std::vector<Vec3> at_end;int changed=0;
 for(int field=1;field<5000;++field) {
  s.field(0);const int clock=pal_clock(s.panel.elapsed_fields);
  if(s.scenario.cinematic_end_clock>=0 && !end_field) {
   if(s.scenario.cinematic_end_clock!=expected)throw std::runtime_error("Wrong original End timestamp");end_field=s.panel.elapsed_fields;
   for(const auto& a:s.scenario.actors)at_end.push_back(a.position);
  }
  if(end_field && !paused && clock>=expected+3000) {
   s.field(8);const auto frozen=s.panel.elapsed_fields;for(int i=0;i<20;++i)s.field(0);s.field(8);
   if(s.panel.elapsed_fields!=frozen || s.scenario.result!=MissionResult::flying)throw std::runtime_error("Movie tail pause advanced/ended");paused=true;
  }
  if(end_field && clock<expected+15000 && s.panel.screen==Screen::result)throw std::runtime_error("Movie ends during retained tail");
  if(s.scenario.result==MissionResult::success){exit_field=s.panel.elapsed_fields;break;}
 }
 if(!exit_field || !paused || pal_clock(exit_field)<unsigned(expected+15000) || pal_clock(exit_field-1)>=unsigned(expected+15000))throw std::runtime_error("Movie exit deadline");
 // Equal deadlines retain the order in which the script armed the callbacks.
 // Movie 1 captures 04 and 05 also exercise the original queue directly.
 auto ordered=[&](std::initializer_list<int> pair) {
  const auto& events=s.scenario.fired;
  if(std::search(events.begin(),events.end(),pair.begin(),pair.end())==events.end())
   throw std::runtime_error("Unexpected movie timer order at event "+std::to_string(*pair.begin()));
 };
 if(expected==26000) {ordered({14,8});ordered({15,10});}
 if(expected==32000)ordered({14,9});
 if(expected==36000) {ordered({8,17,4});ordered({22,13});ordered({24,23});}
 for(std::size_t i=0;i<at_end.size();++i){const auto& a=s.scenario.actors[i];if(a.position.x!=at_end[i].x || a.position.y!=at_end[i].y || a.position.z!=at_end[i].z)++changed;}
 std::cout<<"PASS End_clock "<<expected<<" End_field "<<end_field<<" exit_field "<<exit_field<<" exit_clock "<<pal_clock(exit_field)<<" actors_moving_after_End "<<changed<<" paused_fields20\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
