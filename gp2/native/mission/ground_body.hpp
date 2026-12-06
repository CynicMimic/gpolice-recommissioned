#pragma once
#include "ground_motion.hpp"

namespace woj::mission::steering {
// Ground attachment mode 0x200000 in 8005f80c. Its orientation is separate
// from the parent's steering angles, and it never changes horizontal speed.
struct GroundBody {
    int yaw=0,roll=0,pitch=0;
    Matrix orientation{};
    void update(const SteeringTables& t,int clearance,int distance,Vector normal,
                Vector& velocity,bool& grounded) {
        if(grounded && distance>=0) {
            const auto inverse=heading_matrix(t,-yaw);
            Vector local{};
            for(int i=0;i<3;++i)local[i]=std::int16_t((normal[0]*inverse[i]+normal[1]*inverse[i+3]+normal[2]*inverse[i+6])>>14);
            auto toward=[](int angle,int goal) {
                const unsigned old=std::uint16_t(angle),next=std::uint16_t(goal);
                unsigned distance=old>next?old-next:next-old;
                if(distance>32768)distance=65536-distance;
                return int(std::int16_t(angle+(((old+distance)&65535)==next?1:-1)*std::min(int(distance),100)));
            };
            roll=toward(roll,t.polar(local[1],-local[0]).angle);
            pitch=toward(pitch,t.polar(local[1],local[2]).angle);
        }
        orientation=euler(t,roll,pitch,yaw);
        grounded=true;
        if(distance<0)return;
        const int gap=distance-clearance;
        if(gap>=500) {velocity[1]-=100;grounded=false;}
        else velocity[1]=gap?-gap:1;
    }
};
}
