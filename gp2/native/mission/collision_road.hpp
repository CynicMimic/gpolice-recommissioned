#pragma once
#include "collision.hpp"
#include "steering.hpp"
#include <cstdlib>

namespace woj::mission {
// Ground vehicle GAMEGYRO alternate routine 80121558. Its three independent
// signed-Q14 products also reflect the road-wheel heading.
inline CollisionVector road_reflect(CollisionVector in, CollisionVector normal) {
    auto product=[](int a,int b) {
        const int round=(a ^ b)<0 ? -8192 : 8192;
        return static_cast<std::int16_t>((a*b+round)>>14);
    };
    for (int i=0;i<3;++i)
        in[i]=static_cast<std::int16_t>(2*product(normal[i],product(normal[i],in[i]))-in[i]);
    return in;
}
inline CollisionVector road_impact(const SteeringTables& tables,CollisionVector velocity,CollisionVector normal) {
    for (int& n:velocity)n=-n;
    const auto direction=steering::normalized(tables,velocity);
    int dot=0;
    for(int i=0;i<3;++i) dot+=direction[i]*normal[i];
    const int magnitude=steering::length(tables,velocity)*(16384-std::int16_t(dot>>14))/16384;
    auto bounce=road_reflect(direction,normal);
    for(int& n:bounce)n=int(std::int64_t(n)*magnitude>>14);
    return bounce;
}
inline int road_impact_heading(const SteeringTables& t,int yaw,int previous,CollisionVector normal) {
    const unsigned angle=std::uint16_t(yaw+32768);
    // 80121c54 mirrors each quadrant before dropping the low four bits.
    const int index=angle<=16384 ? angle>>4 : angle<=32768 ? (32768-angle)>>4 :
                    angle<=49152 ? (angle-32768)>>4 : (65536-angle)>>4;
    const int x=4*t.quarter_sine[index]*(angle>32768?-1:1);
    const int z=4*t.quarter_sine[1024-index]*(angle>16384 && angle<=49152?-1:1);
    const auto dir=road_reflect({x,0,z},normal);
    const int dx=dir[0]*1000+(dir[0]<0?-8192:8192), dz=dir[2]*1000+(dir[2]<0?-8192:8192);
    int heading=t.polar(dz,dx).angle;
    if (std::abs(int(std::int16_t(heading-previous)))>16384)heading+=32768;
    return std::uint16_t(heading);
}
} // namespace woj::mission
