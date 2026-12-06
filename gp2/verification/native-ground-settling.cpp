#include "session.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv)try{
 if(argc<3)return 2;SDL_Init(SDL_INIT_AUDIO);const auto assets=std::filesystem::path(argv[1]);auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);int field=0;
 for(int arg=2;arg<argc;++arg){const int goal=std::stoi(argv[arg]);while(field<goal){s.field(0);++field;}
  for(int id=5;id<=12;++id){const auto&a=s.scenario.actors.at(id);std::cout<<field<<' '<<s.scenario.source_clock()<<' '<<id<<' '<<int(a.position.x)<<' '<<int(a.position.y)<<' '<<int(a.position.z)<<' '<<a.steering.last_clock<<' '<<a.steering.next_callback<<' '<<a.ground_motion.speed<<' '<<a.ground_mode<<' '<<a.ground_motion.yaw<<'\n';}
 }
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
