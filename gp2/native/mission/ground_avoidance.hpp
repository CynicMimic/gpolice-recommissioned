#pragma once
#include "steering.hpp"
#include "collision.hpp"
#include <algorithm>
#include <optional>

namespace woj::mission::steering {
struct GroundGate {Vector center{},half{};};
struct GroundAvoidance {
    Vector lo{},hi{};
    std::array<std::array<Vector,5>,3> paths{};
    std::array<unsigned,3> costs{};
    std::array<bool,3> gate{};
    unsigned mask=0,weight=0x80000000u;
};
inline GroundAvoidance ground_paths(const SteeringTables& t,Vector position,Vector velocity,int peak,const Matrix& frame) {
    GroundAvoidance out;
    int speed=distance(velocity);
    if(!speed)return out;
    speed=std::max(speed,peak/2);
    const int rate=(speed*50)>>8;if(!rate)return out;
    const int step=int((unsigned(((16384/rate)/5)*speed*25)&0x7fffffffu)>>7);
    const auto horizontal=t.polar(velocity[2],velocity[0]);
    const int yaw=horizontal.angle,pitch=t.polar(horizontal.radius,-velocity[1]).angle;
    auto mul=[](int a,int b){return int((std::int64_t(a)*b)>>14);};
    const int flat=mul(step,t.cosine(pitch)),vertical=mul(step,-t.sine(pitch));
    for(int route=0;route<3;++route) {
        Vector point=position;const int angle=yaw+(route==1?-8192:route==2?8192:0);
        for(auto& p:out.paths[route]) {point[0]+=mul(flat,t.sine(angle));point[1]+=vertical;point[2]+=mul(flat,t.cosine(angle));p=point;}
    }
    const auto right=normalized(t,{frame[0],0,frame[2]}),up=normalized(t,{0,frame[4],0});
    for(int i=0;i<3;++i) {
        const int f=mul(frame[6+i],6144),r=mul(right[i],6144),u=mul(up[i],6144),center=position[i]+f;
        out.lo[i]=std::min({position[i],center-r,center+r,center-u,center+u,center+f});
        out.hi[i]=std::max({position[i],center-r,center+r,center-u,center+u,center+f});
    }
    return out;
}
inline void ground_costs(GroundAvoidance& out,const std::vector<const CollisionVolume*>& volumes,
                         const std::optional<GroundGate>& gate) {
    if(volumes.empty())return;
    for(int route=0;route<3;++route) {
        int count=5;
        if(gate)for(int i=0;i<5;++i) {
            bool inside=true;
            for(int axis=0;axis<3;++axis)if(std::abs(out.paths[route][i][axis]-gate->center[axis])>gate->half[axis])inside=false;
            if(inside){out.gate[route]=true;count=i;break;}
        }
        unsigned total=0;
        for(const auto* volume:volumes) {
            if(volume->shape==1651 || volume->shape==2266 ||
               out.paths[route][0][1]>volume->center[1]+volume->half[1])continue;
            // 800c5be8 retains raw world Y extent but shifts X/Z by8.
            // Preserve that original asymmetry, including its narrow costs.
            unsigned peak=0;
            for(int i=0;i<count;++i) {
                unsigned squared=0;bool far=false;
                for(int axis:{0,2}) {
                    const int delta=out.paths[route][i][axis]-volume->center[axis];
                    for(int gap:{delta-(volume->half[axis]>>8),-delta-(volume->half[axis]>>8)}) {
                        const int d=gap>>4;
                        if(d>32767){far=true;break;}
                        if(d>0)squared+=unsigned(d*d);
                    }
                    if(far)break;
                }
                if(far)continue;
                if(!squared){peak=0x80000000u;break;}
                peak=std::max(peak,0x40000000u/squared);
            }
            if(peak==0x80000000u){total=peak;break;}
            total=std::min(total+peak,0x40000000u);
        }
        out.costs[route]=total;
    }
    constexpr unsigned blocked[]={1,8,16},course[]={32,256,512};
    unsigned mask=1024,winner=0,gate_mask=31,gate_winner=0,gate_best=0x80000000u;
    for(int i=0;i<3;++i) {
        const unsigned cost=out.costs[i];
        if(!(cost&0x80000000u))mask&=~1024u;
        if(cost>230)mask|=blocked[i];
        if(out.gate[i]) {
            gate_mask&=~blocked[i];
            if(cost<gate_best){gate_best=cost;gate_winner=course[i];}
        } else if(cost<out.weight){out.weight=cost;winner=course[i];}
    }
    out.mask=gate_mask!=31?gate_mask|gate_winner:mask|winner;
}
}
