#include "../ground_turret.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv){if(argc!=2)return 2;auto t=load_steering_tables(argv[1]);int type,index,roll,body_pitch,heading,yaw,pitch,secondary;steering::Vector p;while(std::cin>>type>>index>>p[0]>>p[1]>>p[2]>>roll>>body_pitch>>heading>>yaw>>pitch>>secondary){auto s=ground_turrets(type)[index];auto m=ground_turret_mount(t,s,p,steering::euler(t,roll,body_pitch,heading),yaw,pitch,secondary);for(int x:m.position)std::cout<<x<<' ';for(int x:m.pivot)std::cout<<x<<' ';for(int i=0;i<9;++i)std::cout<<m.basis[i]<<(i==8?'\n':' ');}}
