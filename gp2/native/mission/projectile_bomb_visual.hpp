#pragma once
#include "steering.hpp"
namespace woj::mission {
// Original bomb constructor80069148..69afc. The random rotations precede
// the type12 velocity jitter; type2 consumes two angles then restores input.
inline steering::Matrix bomb_visual_pose(const SteeringTables& tables,int type,
                                         steering::Matrix incoming,int heading,unsigned& random) {
    if(type==7)return {16384,0,0,0,16384,0,0,0,16384};
    if(type==9)return steering::body_matrix(tables,0,-8192,heading);
    if(type==2) {steering::next_random(random);steering::next_random(random);return incoming;}
    if(type==1 || type==5 || type==11 || type==12) {
        const int pitch=steering::next_random(random)-32767;
        const int yaw=steering::next_random(random)-32767;
        return steering::body_matrix(tables,0,pitch,yaw);
    }
    return incoming;
}
}
