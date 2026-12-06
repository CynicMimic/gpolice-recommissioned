#include "vehicle_raptor.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) {
    if(argc<2 || argc>3)return 1;auto t=load_steering_tables(argv[1]);
    int count;
    while(std::cin>>count) {
        RaptorMotion r;r.leg_height=200;r.rendered_pose={r.standing_positions(t),r.standing_rotations(t)};
        for(int i=0;i<count;++i) {
            std::cin>>r.clock>>r.gait_flags>>r.mode>>r.forward>>r.side>>r.side_mode>>r.gait_scale>>r.movement_direction;
            r.advance_model_gait(t);
            for(auto name:{0x100dfu,0x100e0u,0x100e1u,0x100e6u,0x100e4u,0x100e5u,0x100e9u,0x100eau,0x100d6u,0x100d7u})
                for(auto v:r.rendered_pose.positions.at(name))std::cout<<v<<' ';
            for(auto name:{0x100dfu,0x100e0u,0x100e1u,0x100e6u})for(auto v:r.rendered_pose.rotations.at(name))std::cout<<v<<' ';
            if(argc==3)std::cout<<r.gait_sound.resource<<' '<<r.gait_sound.volume<<' '<<r.gait_sound.pan<<' '<<r.gait_sound.pitch;
            std::cout<<'\n';
        }
    }
}
