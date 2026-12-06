#include "session.hpp"
#include <fstream>
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv)try {
 if(argc<5)return 2;SDL_Init(SDL_INIT_AUDIO);auto assets=std::filesystem::path(argv[1]);auto world=load_world(assets/"world.bin");MissionAudio audio(assets/"audio");Session s(world,assets,audio,false);const int mode=std::stoi(argv[2]);std::ifstream in(argv[3]);std::vector<int> body;for(int clock;in>>clock;)body.push_back(clock);auto&a=s.scenario.actors.at(10);if(mode&1)a.ground_wake_delay=18;int field=0;std::size_t cursor=0;
 for(int n=4;n<argc;++n){int goal=std::stoi(argv[n]);while(field<goal){if((mode&2)&&cursor<body.size())a.ground_body_clock=body[cursor];s.field(0);++field;if(mode&2)while(cursor<body.size()&&body[cursor]<=s.scenario.source_clock())++cursor;}
 std::cout<<field<<' '<<s.scenario.source_clock()<<' '<<int(a.position.x)<<' '<<int(a.position.y)<<' '<<int(a.position.z)<<' '<<a.ground_wake_delay<<' '<<a.steering.last_clock<<' '<<a.steering.next_callback<<' '<<a.ground_body_clock<<' '<<a.ground_motion.speed<<'\n';}
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
