#include "../ground_turret.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv){auto t=load_steering_tables(argv[1]);int row,period,orbital,heading;unsigned seed;steering::Vector p,d,v;while(std::cin>>row>>period>>orbital>>seed>>p[0]>>p[1]>>p[2]>>d[0]>>d[1]>>d[2]>>v[0]>>v[1]>>v[2]>>heading){GroundTurretSpec s;s.row=row;s.interval=period;auto a=placed_turret_fixed_aim(t,s,p,d,v,heading,orbital,seed);std::cout<<a.yaw<<' '<<a.pitch<<' '<<a.range<<' '<<seed<<'\n';}}
