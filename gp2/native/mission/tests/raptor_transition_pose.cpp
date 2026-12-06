#include "vehicle_raptor.hpp"
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=2)return 1;auto t=woj::mission::load_steering_tables(argv[1]);
    woj::mission::RaptorMotion r;
    int state,phase;
    while(std::cin>>state>>phase>>r.leg_height>>r.gait_scale) {
        woj::mission::RaptorMotion::GaitPose previous{r.standing_positions(t),r.standing_rotations(t)};
        for(auto name:{0x100dfu,0x100e0u,0x100e4u,0x100e9u,0x100d6u})for(auto& value:previous.positions[name])std::cin>>value;
        previous.positions[0x100d7]=previous.positions[0x100d6];
        previous.positions[0x100e5]=previous.positions[0x100e4];previous.positions[0x100ea]=previous.positions[0x100e9];
        auto pose=r.transition_pose(t,state,phase,previous);auto p=pose.positions;auto m=pose.rotations;
        for(auto name:{0x100dfu,0x100e0u,0x100e1u,0x100e6u,0x100e4u,0x100e5u,0x100e9u,0x100eau,0x100d6u,0x100d7u})
            for(auto v:p.at(name))std::cout<<v<<' ';
        for(auto name:{0x100dfu,0x100e0u,0x100e1u,0x100e6u})for(auto v:m.at(name))std::cout<<v<<' ';
        std::cout<<'\n';
    }
}
