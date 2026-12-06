#pragma once
#include "steering.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
namespace woj::mission {
struct UrbanSkyPrimitive {
    int top_left,top_right,bottom_left,bottom_right;
    std::array<int,3> colour;
};
// GP3DGR 800c8c70–800c8f28. Coordinates are in the original 320x256 view.
inline UrbanSkyPrimitive urban_sky(const SteeringTables& tables,int pitch,int roll,int height,
                                   std::array<std::uint8_t,3> colour) {
    const int horizon=128+pitch*256/10486;
    const int cosine=tables.cosine(roll);
    const int slope=cosine ? tables.sine(roll)*160/cosine : 256;
    const int left=horizon-slope,right=horizon+slope;
    const int steps=height<0 ? 0 : height/5000*10;
    const int fade=steps<501 ? 256-steps*256/500 : 0;
    return {std::min(0,left-200),std::min(0,right-200),left<0 ? 1 : std::min(left,256),right<0 ? 1 : std::min(right,256),
            {colour[0]*fade/256,colour[1]*fade/256,colour[2]*fade/256}};
}
// Widescreen (Hor+) continuation: the same top and bottom edge rules evaluated
// at canvas column x outside 0..320. At x=0 and x=320 this equals urban_sky().
// `fov` > 1 is a wider [Camera] FOVDegrees: the horizon offset and the
// 200-row gradient shrink by that scale; the roll slope is unchanged.
struct UrbanSkyColumn { double top, bottom; };
inline UrbanSkyColumn urban_sky_column(const SteeringTables& tables,int pitch,int roll,double x,double fov=1) {
    const double horizon=fov>1 ? 128+pitch*256/10486.0/fov : double(128+pitch*256/10486);
    const int cosine=tables.cosine(roll);
    const int slope=cosine ? tables.sine(roll)*160/cosine : 256;
    const double edge=horizon-slope+2.0*slope*x/320;
    return {std::min(0.0,edge-200/std::max(1.0,fov)),edge<0 ? 1.0 : std::min(edge,256.0)};
}
}
