#include "session.hpp"
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc<4)return 2;SDL_Init(SDL_INIT_AUDIO);auto assets=std::filesystem::path(argv[1]);auto w=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(w,assets,audio,false);const int id=std::stoi(argv[2]);int field=0;
 for(int n=3;n<argc;++n){int goal=std::stoi(argv[n]);while(field<goal){s.field(0);++field;}const auto&a=s.scenario.actors.at(id);const auto&m=a.npc_raptor;std::cout<<field<<' '<<s.scenario.source_clock()<<' '<<int(a.position.x)<<' '<<int(a.position.y)<<' '<<int(a.position.z)<<' '<<m.mode<<' '<<m.speed<<' '<<m.gait_scale<<' '<<m.stride[2]<<' '<<m.clock<<' '<<a.steering.next_callback<<'\n';}
 const auto before=s.scenario.actors.at(id);const int clock=s.scenario.source_clock();s.field(8);for(int n=0;n<20;++n)s.field(0);const auto&after=s.scenario.actors.at(id);
 if(clock!=s.scenario.source_clock()||before.position.x!=after.position.x||before.position.y!=after.position.y||before.position.z!=after.position.z||before.npc_raptor.clock!=after.npc_raptor.clock)throw std::runtime_error("Pause advanced NPC Raptor");
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
