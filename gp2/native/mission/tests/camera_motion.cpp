#include "../camera_motion.hpp"
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    const auto tables=woj::mission::load_steering_tables(argv[1]);
    woj::mission::steering::Vector delta,drift;
    int speed,waypoint;
    while(std::cin>>delta[0]>>delta[1]>>delta[2]>>speed>>waypoint>>drift[0]>>drift[1]>>drift[2]) {
        const auto p=woj::mission::camera_motion_plan(tables,delta,speed,waypoint,drift);
        for(auto v:p.velocity)std::cout<<v<<' ';
        std::cout<<p.interval<<' '<<p.arrived<<' '<<p.teleport<<'\n';
    }
}
