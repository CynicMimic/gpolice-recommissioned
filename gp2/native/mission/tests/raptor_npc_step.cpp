#include "../vehicle_raptor_npc.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) {
    if(argc!=2)return 2;auto t=load_steering_tables(argv[1]);
    int elapsed,height;RaptorMotion m;RaptorNavigation n;
    while(std::cin>>m.mode) {
        std::cin>>m.side_mode>>m.forward_command>>m.side_command>>m.forward>>m.side>>m.speed
            >>m.gait_scale>>m.stride[2]>>m.direction_mode>>m.movement_direction>>m.heading>>m.ground_clearance>>elapsed;
        for(int& v:m.velocity)std::cin>>v;
        std::cin>>m.jet_charge>>n.jump_clock>>n.jump_type>>height>>m.previous_side_mode>>n.landing_clock;
        m.desired_speed=0;m.turn_in_place=0;m.hover_roll=m.hover_pitch=m.bank=0;m.clock=10000-elapsed;
        n.advance(m,t,10000,m.ground_clearance,100000,height,m.body(t));
        for(int v:{m.mode,m.side_mode,m.contact_phase,m.forward_command,m.side_command,m.forward,m.side,m.speed,m.gait_scale,m.desired_speed,m.movement_direction})std::cout<<v<<' ';
        for(int v:m.velocity)std::cout<<v<<' ';
        std::cout<<m.jet_charge<<' '<<n.jump_clock<<' '<<n.landing_clock<<' '<<m.hover_roll<<' '<<m.hover_pitch<<'\n';
    }
}
