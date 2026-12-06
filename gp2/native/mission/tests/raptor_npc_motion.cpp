#include "../vehicle_raptor.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) {
    if(argc!=2)return 2;auto t=load_steering_tables(argv[1]);
    RaptorMotion m;int elapsed;
    while(std::cin>>m.mode) {
        std::cin>>m.side_mode>>m.contact_phase>>m.forward_command>>m.side_command>>m.forward>>m.side>>m.speed
            >>m.gait_scale>>m.stride[2]>>m.direction_mode>>m.movement_direction>>m.heading>>m.ground_clearance>>elapsed;
        for(int& v:m.velocity)std::cin>>v;
        m.turn_in_place=0;m.hover_roll=m.hover_pitch=m.bank=0;m.jet_charge=2000;
        m.move(t,elapsed,m.body(t));
        for(int v:{m.mode,m.side_mode,m.forward_command,m.side_command,m.forward,m.side,m.speed,m.gait_scale,m.desired_speed,m.movement_direction})std::cout<<v<<' ';
        std::cout<<m.velocity[0]<<' '<<m.velocity[1]<<' '<<m.velocity[2]<<'\n';
    }
}
