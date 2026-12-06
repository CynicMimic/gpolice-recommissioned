#include "../ground_turret.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv){auto t=load_steering_tables(argv[1]);int type,hrc,heading,yaw,pitch,secondary;steering::Vector origin;while(std::cin>>type>>hrc>>origin[0]>>origin[1]>>origin[2]>>heading>>yaw>>pitch>>secondary){auto s=placed_turret_spec(type,hrc,0,&t);auto m=ground_turret_mount(t,s,origin,steering::heading_matrix(t,heading),yaw,pitch,secondary);bool first=true;auto print=[&](auto a){for(auto v:a){if(!first)std::cout<<' ';first=false;std::cout<<v;}};print(m.position);print(m.pivot);print(m.basis);std::cout<<'\n';}}
