#pragma once
#include "smoke_effects.hpp"
#include <optional>
#include "flight_geometry.hpp"
namespace woj::mission {
// MAING 80063ec8/800641ac submit one fire animation and one shrinking glow
// per sample inside the oriented placed object's collision box.
inline void placed_blast_layers(std::vector<MeshEffect>& effects,Vec3 origin,Vec3 half,
    int bursts,unsigned now,const SteeringTables& tables,unsigned& seed,
    std::optional<unsigned> motion_seed={}) {
    auto random=[&]{return steering::next_random(seed);};
    const auto extents=flight_math::fixed(half);
    int occupied=std::count_if(effects.begin(),effects.end(),[](const MeshEffect& e){return e.budgeted;});
    for(int i=0;i<bursts && (motion_seed || occupied<35);++i) {
        steering::Vector offset{};
        for(int axis=0;axis<3;++axis)if(motion_seed?extents[axis]!=0:extents[axis]>0)
            offset[axis]=int(random())%(2*extents[axis])-extents[axis];
        const auto direction=steering::normalized(tables,offset);
        // 800640a8 takes speed from the shared stream. Replay its saved
        // state locally since the simulation has already advanced it.
        const int speed=(motion_seed?steering::next_random(*motion_seed):random())%500;
        MeshEffect fire;
        fire.origin={origin.x+offset[0],origin.y+offset[1],origin.z+offset[2]};
        for(int axis=0;axis<3;++axis)fire.velocity[axis]=int(direction[axis])*speed>>14;
        fire.start=fire.last=now;fire.delay=i*75;fire.budgeted=true;
        fire.use_basis=true;fire.basis={16384,0,0,0,16384,0,0,0,16384};
        auto glow=fire;
        fire.model=4942;fire.duration=1500+random()%400;
        // The PAL submitter tests its 35-slot pool after choosing duration.
        if(occupied>=35)continue;
        fire.start_scale=1256;fire.end_scale=3256;fire.alpha=true;
        bool alternate=false;
        choose_fire_animation(fire,alternate,random);
        if(alternate)fire.end_scale>>=5;
        else for(int frame=4942;frame<=4956;++frame)fire.frames.push_back(frame);
        effects.push_back(std::move(fire));
        if(++occupied==35)continue;
        glow.model=4978;glow.duration=1700;glow.start_scale=1400;glow.end_scale=4;
        effects.push_back(std::move(glow));++occupied;
    }
}
// 80068728: two counter-rotating, fading SHP5092 sheets. This helper also
// resets the descriptor basis to identity before the following fire layers.
inline void destruction_sheets(std::vector<MeshEffect>& effects,Vec3 origin,
    steering::Vector velocity,unsigned now,unsigned other_budgeted=0) {
    for(int sign:{-1,1}) {
        MeshEffect e;e.origin=origin;e.velocity=velocity;e.model=5092;e.duration=800;
        e.start=e.last=now;e.start_scale=512;e.end_scale=384;e.rotation=sign*5370;
        e.angular_velocity=-sign*20480;e.fade=true;e.fade_rgb={127,127,127};e.budgeted=true;
        e.use_basis=true;e.basis={16384,0,0,0,16384,0,0,0,16384};
        if(other_budgeted+std::count_if(effects.begin(),effects.end(),[](const auto& x){return x.budgeted;})<35)
            effects.push_back(e);
    }
}
// MAING800765f8 shared final-destruction layers: ordinary urban aircraft and
// the delayed Orion finale both dispatch this same original callback.
// Sparks/radial smoke and physical debris are separate original helpers.
template<class Rand> void orion_secondary_effects(std::vector<MeshEffect>& effects,
    Vec3 origin,const steering::Matrix&,std::array<int,3> velocity,
    unsigned now,Rand&& random) {
    auto append=[&](Vec3 position,int model,int count,int life,int delay,int from,int to,
                    std::array<int,3> motion={}) {
        MeshEffect e;e.origin=position;e.model=model;e.duration=life;e.delay=delay;
        e.start_scale=from;e.end_scale=to;e.start=e.last=now;e.velocity=motion;
        e.budgeted=true;e.alpha=count>1;e.basis={16384,0,0,0,16384,0,0,0,16384};e.use_basis=true;
        if(count>1)for(int n=0;n<count;++n)e.frames.push_back(model+n);
        if(std::count_if(effects.begin(),effects.end(),[](const MeshEffect& x){return x.budgeted;})<35)
            effects.push_back(e);
    };
    append(origin,4978,1,1300,0,1100,4);
    append(origin,4957,13,900,120,500,700);
    const int core=int(random())%156;
    append(origin,4942,15,1050,100,256+core,512+core);
    static constexpr int signs[4][3]={{1,1,1},{1,1,-1},{1,-1,-1},{-1,-1,-1}};
    static constexpr int delays[]={200,350,500,650};
    for(int n=0;n<4;++n) {
        Vec3 p=origin;double* axes[]={&p.x,&p.y,&p.z};
        for(int axis=0;axis<3;++axis)*axes[axis]+=signs[n][axis]*(int(random())%2500);
        const int size=int(random())%128;
        std::array<int,3> drift{};
        if(n>=2)for(int axis=0;axis<3;++axis)drift[axis]=velocity[axis]/8;
        append(p,4942,15,1050,delays[n],256+size,512+size,drift);
    }
}
}

namespace woj::mission {
// 8006362c: the chunk's timed breakup keeps four visible descriptors. Fifteen
// additional random draws fill discarded descriptors before the final smoke.
inline void fragment_secondary_effects(std::vector<MeshEffect>& effects,Vec3 origin,
    steering::Vector velocity,unsigned now,unsigned& seed) {
    auto add=[&](int model,int count,int life,int delay,int from,int to,steering::Vector drift) {
        MeshEffect e;e.origin=origin;e.model=model;e.duration=life;e.delay=delay;
        e.start_scale=from;e.end_scale=to;e.start=e.last=now;e.velocity=drift;
        e.alpha=count>1;e.use_basis=true;e.basis={16384,0,0,0,16384,0,0,0,16384};
        for(int n=0;count>1 && n<count;++n)e.frames.push_back(model+n);
        effects.push_back(e);
    };
    add(4978,1,1000,0,1100,4,velocity);
    const int size=steering::next_random(seed)%156;
    auto drift=velocity;for(auto& v:drift)v=v*3/4;
    add(4942,15,1000,400,256+size,512+size,drift);
    drift=velocity;for(auto& v:drift)v/=2;
    add(4942,15,1000,100,256+size,512+size,drift);
    for(int n=0;n<15;++n)steering::next_random(seed);
    add(4957,13,900,120,500,700,drift);
}
}
