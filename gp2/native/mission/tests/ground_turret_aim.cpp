#include "../ground_turret.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv){if(argc!=2)return 2;auto t=load_steering_tables(argv[1]);GroundTurretSpec s;steering::Vector p,d,v;int h;while(std::cin>>s.row){for(auto&x:p)std::cin>>x;for(auto&x:d)std::cin>>x;for(auto&x:v)std::cin>>x;std::cin>>h;auto a=ground_turret_aim(t,s,p,d,v,h);std::cout<<a.yaw<<' '<<a.pitch<<' '<<a.range<<'\n';}}
