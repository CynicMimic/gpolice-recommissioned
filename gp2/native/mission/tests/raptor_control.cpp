#include "vehicle_raptor.hpp"

#include <iostream>

using namespace woj::mission;

int main(int argc,char** argv) {
    if(argc!=2 && argc!=3)return 2;
    const auto tables=load_steering_tables(argv[1]);
    int heading,count;
    while(std::cin>>heading>>count) {
        RaptorMotion r;
        r.heading=heading;
        r.clock=r.jump_start=20000;
        for(int i=0;i<count;++i) {
            unsigned pad;
            int elapsed,clearance;
            if(!(std::cin>>pad>>elapsed>>clearance))return 3;
            const auto chassis=r.update(tables,pad,elapsed,clearance);
            for(int value:{r.mode,r.side_mode,r.contact_phase,r.forward_command,r.side_command,
                          r.forward,r.side,r.speed,r.gait_scale,r.desired_speed,r.turn_in_place,
                          r.gait_flags,r.heading,r.aim,r.aim_rate,r.turn_rate,r.contact,r.jet_charge})
                std::cout<<value<<' ';
            for(const auto& vector:{r.velocity,r.stride,r.root})for(int value:vector)std::cout<<value<<' ';
            for(int value:{r.leg_height,r.jet_state,r.hover_roll,r.hover_pitch,r.bank,r.jet_angle,r.flags})
                std::cout<<value<<' ';
            for(const auto& matrix:{chassis,r.head(tables,chassis)})for(int value:matrix)std::cout<<value<<' ';
            if(argc==3)std::cout<<r.cockpit_x<<' '<<r.cockpit_height<<' '<<r.cockpit_bank;
            std::cout<<'\n';
        }
    }
}
