#include "session.hpp"
#include "mission_files.hpp"
#include <iostream>
#include <set>
using namespace woj::mission;
int main(int argc,char**argv){if(argc!=2)return 2;SDL_Init(SDL_INIT_AUDIO);auto w=load_world(std::filesystem::path(argv[1])/"world.bin");MissionAudio audio(std::filesystem::path(argv[1])/"audio");Session s(w,argv[1],audio,false);auto files=load_mission_files(argv[1]);auto p=decode_program(files.script);std::set<int> seen;
 for(int event:{0,1})for(const auto& action:p.events.at(event).actions)if(action.code==5){int subject=action.args[0],at=p.objects.at(subject);std::vector<int> ids;
  if(mission_word(files.script,at+4)==-1){for(int k=0;k<mission_word(files.script,at+8);++k){int ref=mission_word(files.script,at+12+k*4);ids.push_back(std::find(p.objects.begin(),p.objects.end(),ref)-p.objects.begin());}}
  else ids.push_back(subject);
  for(int id:ids){const auto&a=s.scenario.actors.at(id);if(id==s.scenario.player_id||!a.active||(a.actor_class!=1&&a.actor_class!=3)||!seen.insert(id).second)continue;std::cout<<id<<' '<<a.steering.type<<' '<<a.steering.activation_clock<<' '<<a.steering.next_callback<<'\n';}}
}
