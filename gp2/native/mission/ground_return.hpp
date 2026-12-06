#pragma once
#include "steering.hpp"
#include <algorithm>

namespace woj::mission::steering {
struct GroundReturn {
    Vector velocity{},endpoint{};
    int speed=0,yaw=0,interval=60,heading=0,remaining=-1;
    bool joined=false,rejected=false;
};
inline GroundReturn ground_return(const SteeringTables& tables,Vector position,Vector target,
                                  int speed,int cruise,int yaw,bool turret,int lane,int surface,int clearance) {
    // GP3DGR 800ba534. Ground movement completion is the straight-lane handoff.
    GroundReturn out;out.speed=speed;out.yaw=yaw;
    Vector delta{target[0]-position[0],0,target[2]-position[2]};
    const int x=std::abs(delta[0]),z=std::abs(delta[2]);
    if(std::max(x,z)+(std::min(x,z)>>1)<=12000) {
        if((lane&15)!=1) {out.rejected=true;return out;}
        out.endpoint={(target[0]&~4095)+2048,surface+clearance,(target[2]&~4095)+2048};
        out.heading=(lane>>4)&3;out.yaw=std::int16_t(out.heading*16384);out.speed=cruise;
        for(int i=0;i<3;++i)delta[i]=out.endpoint[i]-position[i];
        int distance=length(tables,delta),rate=cruise;
        if(!cruise) {out.interval=120;out.remaining=0;}
        else {
            out.interval=int(unsigned(distance)*256u/unsigned(cruise));
            if(!out.interval) {out.interval=16;return out;}
            rate=int(unsigned(distance)*256u/unsigned(out.interval));
        }
        if(!distance)distance=1;
        for(int i=0;i<3;++i)out.velocity[i]=std::int32_t(unsigned(delta[i])*unsigned(rate))/distance;
        out.joined=true;
        return out;
    }
    out.speed=speed<cruise?speed+1000:cruise;
    if(out.speed>0) {
        const int difference=std::int16_t(tables.polar(delta[2],delta[0]).angle-yaw);
        out.yaw=std::int16_t(yaw+std::clamp(difference,turret?-500:-256,turret?500:256));
    }
    out.velocity={int((std::int64_t(tables.sine(out.yaw))*out.speed)>>14),0,
                  int((std::int64_t(tables.cosine(out.yaw))*out.speed)>>14)};
    return out;
}
}
