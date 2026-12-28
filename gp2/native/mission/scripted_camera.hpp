#pragma once

#include "flight_geometry.hpp"
#include "steering.hpp"

namespace woj::mission {
struct CameraView {Vec3 eye; steering::Matrix basis;};

// MAING 80088398–80088684 selects a world-space tracking eye and looks at the second actor.
inline CameraView scripted_camera(const SteeringTables& tables,steering::Vector eye,steering::Vector target,
                                  int actor_class,bool camera_clearance,int mode,const steering::Vector& offset) {
    if(mode==3) {
        for(int k=0;k<3;++k) eye[k]+=offset[k];
    } else if(actor_class!=12) {
        steering::Vector backwards{};
        for(int k=0;k<3;++k) backwards[k]=eye[k]-target[k];
        const auto matrix=steering::direction_basis(tables,backwards);
        const int distance=actor_class==5 ? 6000 : 12000;
        const int height=actor_class==5 ? 2200 : 3000;
        const int minimum_y=eye[1]+300;
        for(int k=0;k<3;++k) eye[k]+=((distance*matrix[6+k])>>14)+((height*matrix[3+k])>>14);
        if(camera_clearance) eye[1]=std::max(eye[1],minimum_y);
    }
    steering::Vector direction{};
    for(int k=0;k<3;++k) direction[k]=target[k]-eye[k];
    return {flight_math::world_vec(eye),steering::direction_basis(tables,direction)};
}
}
