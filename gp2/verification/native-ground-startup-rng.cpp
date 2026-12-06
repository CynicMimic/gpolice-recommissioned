#include "session.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv){SDL_Init(SDL_INIT_AUDIO);auto assets=std::filesystem::path(argv[1]);auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);for(const auto&a:s.scenario.actors)if(a.active && a.actor_class==4)std::cout<<a.id<<' '<<a.steering.type<<' '<<a.ground_spawn_road<<' '<<a.ground_wake_delay<<' '<<a.ground_turret[0].next<<' '<<a.ground_turret[1].next<<' '<<(a.turret_initialized?a.next_turret_clock:0)<<'\n';std::cout<<"seed "<<s.scenario.randomState()<<'\n';}
