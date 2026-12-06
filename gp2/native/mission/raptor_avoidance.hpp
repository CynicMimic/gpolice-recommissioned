#pragma once
#include "ground_avoidance.hpp"
namespace woj::mission::steering {
struct RaptorAvoidance : GroundAvoidance {int obstacle_height=0x100000,jump_type=0,heading=0;};
inline RaptorAvoidance raptor_paths(const SteeringTables& t,Vector position,Vector velocity,int speed,const Matrix& frame) {
    RaptorAvoidance out;if((unsigned(speed)>>3)==0)return out;
    const int yaw=t.polar(velocity[2],velocity[0]).angle,step=(speed>>4)<<4;
    auto mul=[](int a,int b){return int((std::int64_t(a)*b)>>14);};
    for(int route=0;route<3;++route) {
        auto point=position;const int angle=yaw+(route==1?-8192:route==2?8192:0);
        for(auto& p:out.paths[route]){point[0]+=mul(step,t.sine(angle));point[2]+=mul(step,t.cosine(angle));p=point;}
    }
    const auto right=normalized(t,{frame[0],0,frame[2]}),up=normalized(t,{0,frame[4],0});
    for(int i=0;i<3;++i) {
        const int f=mul(frame[6+i],32768),r=mul(right[i],32768),u=mul(up[i],32768),center=position[i]+f;
        out.lo[i]=std::min({position[i],center-r,center+r,center-u,center+u,center+f});
        out.hi[i]=std::max({position[i],center-r,center+r,center-u,center+u,center+f});
    }
    return out;
}
inline unsigned raptor_cost(RaptorAvoidance& out,int route,const std::vector<const CollisionVolume*>& volumes,const std::optional<GroundGate>& gate) {
    int count=5;
    if(gate)for(int i=0;i<5;++i) {
        bool inside=true;for(int axis=0;axis<3;++axis)if(std::abs(out.paths[route][i][axis]-gate->center[axis])>gate->half[axis])inside=false;
        if(inside){out.gate[route]=true;count=i;break;}
    }
    // 800e1f2c emits both centers and half-extents in world units.
    unsigned total=0;
    for(const auto* volume:volumes) {
        unsigned peak=0;
        for(int i=0;i<count;++i) {
            const auto& p=out.paths[route][i];const int dy=p[1]-volume->center[1],hy=volume->half[1];
            if(((dy-hy)>>4)>0 || ((-hy-dy)>>4)>0)continue;
            unsigned squared=0;bool skip=false;
            for(int axis:{0,2}) {
                const int d=p[axis]-volume->center[axis],half=volume->half[axis];
                for(int gap:{d-half,-d-half})if((gap>>4)>0) {
                    const int value=gap>>4;
                    if(value>32767 || hy+dy<5000){skip=true;break;}
                    squared+=unsigned(value*value);
                }
                if(skip)break;
            }
            if(skip)continue;
            if(hy+dy<5000)squared=0;
            if(!squared) {
                if(out.obstacle_height==0x100000)out.obstacle_height=hy-dy;
                if(out.obstacle_height>4999)return 0x80000000u;
            } else peak=std::max(peak,0x40000000u/squared);
        }
        total=std::min(0x40000000u,total+peak);
    }
    return total;
}
inline void raptor_costs(RaptorAvoidance& out,const std::vector<const CollisionVolume*>& volumes,const std::optional<GroundGate>& gate,int desired) {
    if(volumes.empty())return;
    unsigned mask=0,winner=0,best=0x80000000u,gate_mask=31,gate_winner=0,gate_best=0x80000000u;
    constexpr unsigned blocked[]={1,8,16},course[]={32,256,512};
    for(int i=0;i<3;++i) {
        const auto cost=out.costs[i]=raptor_cost(out,i,volumes,gate);
        if(!i)mask=(cost>>31)<<10;
        else if(!(cost&0x80000000u))mask&=~1024u;
        if(cost>32768)mask|=blocked[i];
        if(out.gate[i]) {gate_mask&=~blocked[i];if(cost<gate_best){gate_best=cost;gate_winner=course[i];}}
        else if(cost<best){best=cost;winner=course[i];}
        if(!i && cost==0x80000000u) {
            out.jump_type=out.obstacle_height>25000?4:out.obstacle_height>16000?3:out.obstacle_height>5000?2:1;
            mask=95;
            if(out.heading<0)out.heading=std::int16_t(out.heading-1);
            if(std::abs(int(std::uint16_t(desired))-int(std::uint16_t(out.heading)))<4096){out.mask=95;return;}
        }
    }
    out.mask=gate_mask==31?mask|winner:gate_mask|gate_winner;
}
}
