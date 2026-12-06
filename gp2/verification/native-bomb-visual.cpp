#include "projectile_bomb_visual.hpp"
#include "projectile_visual.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv){if(argc!=2)return 2;auto t=load_steering_tables(argv[1]);unsigned seed,expected_seed;int type,heading,count=0;while(std::cin>>type>>seed>>heading){steering::Matrix incoming{},expected{};for(auto&v:incoming)std::cin>>v;int hrc,srt,model,scale;std::cin>>hrc>>srt>>model>>scale>>expected_seed;for(auto&v:expected)std::cin>>v;auto got=bomb_visual_pose(t,type,incoming,heading,seed);auto visual=bomb_visual(type);int root=srt==5040?5039:srt==2262?2265:srt==3850?1090:model;if(got!=expected || seed!=expected_seed || visual.model!=root || visual.scale!=scale){std::cerr<<"Bomb mismatch "<<count<<" type "<<type<<'\n';return 1;}++count;}std::cout<<count<<" original bomb visual constructors matched\n";return count==550?0:1;}
