#pragma once
#include "effects.hpp"
namespace woj::mission {
// MAING80096434: detached smoke emitted by active visible missile callbacks.
inline bool missile_has_trail(int type) {
    return type==1 || type==3 || type==7 || type==11 || type==12 || type==13 || type==15 || type==18;
}
inline void missile_trail_effects(std::vector<MeshEffect>& effects,int type,Vec3 position,
    Vec3 previous,std::array<int,3> drift,int age,int speed,unsigned now,const SteeringTables& tables) {
    if(!missile_has_trail(type) || age<0)return;
    MeshEffect e;e.origin=position;e.velocity=drift;e.start=e.last=now;
    if(type==3 || type==12 || type==15) {
        e.model=4993;e.duration=type==3?550:5500;e.start_scale=164;e.end_scale=32;
        effects.push_back(e);return;
    }
    const steering::Vector delta{int(position.x)-int(previous.x),int(position.y)-int(previous.y),int(position.z)-int(previous.z)};
    e.origin={double((int(position.x)+int(previous.x))>>1),double((int(position.y)+int(previous.y))>>1),double((int(position.z)+int(previous.z))>>1)};
    e.use_basis=true;e.basis=steering::direction_basis(tables,delta);
    int count;
    if(type==11 || type==13 || type==18) {
        e.duration=1750;count=std::min(16,age*2/109);
        const int distance=std::uint16_t(tables.root(unsigned(delta[0]*delta[0]+delta[1]*delta[1]+delta[2]*delta[2])));
        const int size=type==11?117:type==18?(distance<=2000?117:distance*117/4300):373+(speed-35000)/90;
        e.start_scale=e.end_scale=std::uint16_t(size);
        const int first=type==11?3372:type==18?3637:3833;
        for(int n=16-count;n<16;++n)e.frames.push_back(first+n);
    } else {
        e.duration=2750;count=std::min(32,age/85);e.start_scale=258;e.end_scale=1548;e.longitudinal_scale=258;
        e.basis=effect_rotate(tables,e.basis,2,std::int16_t(age*24));
        static constexpr int frames[]={5061,5061,5061,5061,5062,5062,5062,5062,
            5063,5063,5063,5063,5064,5064,5064,5064,5065,5065,5065,5065,
            5066,5066,5066,5066,5067,5069,5070,5071,5068,5072,5073,5074};
        for(int n=32-count;n<32;++n)e.frames.push_back(frames[n]);
    }
    if(count) {e.model=e.frames[0];effects.push_back(e);}
}
}
