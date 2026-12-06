#include "vehicle_raptor.hpp"
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=2)return 1;auto t=woj::mission::load_steering_tables(argv[1]);
    woj::mission::RaptorMotion r;
    int run,reverse,frame,fraction;
    while(std::cin>>run>>reverse>>frame>>fraction>>r.gait_scale>>r.leg_height>>r.movement_direction>>r.side_mode>>r.foot_raise[0]>>r.foot_raise[1]) {
        auto pose=r.gait_pose(t,run,reverse,frame,fraction);auto p=pose.positions;auto m=pose.rotations;
        for(auto name:{0x100dfu,0x100e0u,0x100e1u,0x100e6u,0x100e4u,0x100e5u,0x100e9u,0x100eau,0x100d6u,0x100d7u})
            for(auto v:p.at(name))std::cout<<v<<' ';
        for(auto name:{0x100dfu,0x100e0u,0x100e1u,0x100e6u})for(auto v:m.at(name))std::cout<<v<<' ';
        std::cout<<'\n';
    }
}
