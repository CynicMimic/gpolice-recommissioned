#include "session.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc!=2)return 2;SDL_Init(SDL_INIT_AUDIO);const auto assets=std::filesystem::path(argv[1]);auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);
 for(int f=0;f<722;++f)s.field(0);
 std::array<int,8> deadlines{};
 for(int i=5;i<=12;++i){auto&a=s.scenario.actors.at(i);auto&c=a.steering;if(!a.active || c.activation_clock!=15000 || c.next_callback<15001 || c.next_callback>15800)throw std::runtime_error("Movie8 aircraft constructor timing");deadlines[i-5]=c.next_callback;}
 for(int f=722;f<770;++f)s.field(0);
 std::array<int,8> pending{};for(int i=5;i<=12;++i){auto&a=s.scenario.actors.at(i);if(!a.steering.active)throw std::runtime_error("Idle aircraft callbacks absent");pending[i-5]=a.steering.next_callback;if(a.order!=(i<8?4:3))throw std::runtime_error("Movie8 commands missing");}
 s.field(0);
 int waiting=0;for(int i=5;i<=12;++i){const auto& c=s.scenario.actors.at(i).steering;if(pending[i-5]>int(pal_clock(771))){++waiting;if(c.next_callback!=pending[i-5])throw std::runtime_error("Order replaced existing callback deadline");}}
 if(!waiting)throw std::runtime_error("No pending deadline exercised");
 for(int f=771;f<1083;++f)s.field(0);
 for(int i=5;i<=7;++i){const auto&a=s.scenario.actors.at(i);if(!a.steering.active || a.position.z>=a.spawn.z)throw std::runtime_error("Carrier never moved after scheduled command");}
 std::cout<<"PASS Movie8 eight constructor ranges, idle callbacks, "<<waiting<<" retained command deadlines and three moving carriers (722/770/771/1083 neutral fields)\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
