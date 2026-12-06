#include "session.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc<3)return 2;SDL_Init(SDL_INIT_AUDIO);const auto assets=std::filesystem::path(argv[1]);auto w=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(w,assets,audio,false);int field=0;
 for(int n=2;n<argc;++n) {
  int goal=std::stoi(argv[n]);while(field<goal){s.field(0);++field;}
  for(const auto&a:s.scenario.actors)if(a.active&&!a.destroyed&&(a.actor_class==4||a.actor_class==5))
   std::cout<<field<<' '<<s.scenario.source_clock()<<' '<<a.id<<' '<<a.model<<' '<<int(a.position.x)<<' '<<int(a.position.y)<<' '<<int(a.position.z)<<'\n';
 }
 const auto before=s.scenario.actors;const auto clock=s.scenario.source_clock();s.field(8);for(int n=0;n<20;++n)s.field(0);
 if(clock!=s.scenario.source_clock())throw std::runtime_error("Pause advanced source clock");
 for(const auto&a:s.scenario.actors)if(a.position.x!=before[a.id].position.x||a.position.y!=before[a.id].position.y||a.position.z!=before[a.id].position.z||a.ground_body_clock!=before[a.id].ground_body_clock)throw std::runtime_error("Pause advanced placement/body");
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
