#pragma once
#include "effects.hpp"
namespace woj::mission {
// MAING80068410. The urban radial smoke uses ten copies of SHP5091;
// orbital smoke is the separate SHP4901 expanding plane.
template<class Rand> void radial_smoke_effects(std::vector<MeshEffect>& effects,
    Vec3 origin,const steering::Matrix& basis,unsigned now,int strength,
    const SteeringTables& tables,bool space,Rand&& random,unsigned other_budgeted=0) {
    auto append=[&](MeshEffect e) {
        if(other_budgeted+std::count_if(effects.begin(),effects.end(),[](const MeshEffect& x){return x.budgeted;})<35)
            effects.push_back(std::move(e));
    };
    MeshEffect e;e.origin=origin;e.start=e.last=now;e.budgeted=true;
    e.start_scale=16;e.duration=1000;e.fade=true;e.fade_rgb={70,70,70};
    e.use_basis=true;e.basis=basis;
    if(space) {
        e.model=4901;e.end_scale=60000;
        e.basis=effect_rotate(tables,e.basis,0,std::int16_t(13000-int(random())%26000-32768));
        e.basis=effect_rotate(tables,e.basis,1,std::int16_t(13000-int(random())%26000));
        append(e);
    } else {
        e.model=5091;e.frames.assign(21,5091);e.end_scale=strength<0?4000:10000;
        if(strength<0){e.duration=400;e.fade_rgb={10,10,10};}
        for(int k=0;k<10;++k) {
            e.basis=effect_rotate(tables,basis,2,std::int16_t(k*6553));
            for(int axis=0;axis<3;++axis)
                e.velocity[axis]=((int(e.basis[axis+3])*17260)>>14)+((int(e.basis[axis+6])*600)>>14);
            append(e);
        }
    }
}
// MAING80067d40: type7 world contact, including its offset column and
// nested radial smoke. Collision basis and incoming forward are distinct.
template<class Rand> void type7_contact_effects(std::vector<MeshEffect>& effects,
    Vec3 origin,const steering::Matrix& basis,const steering::Matrix& incoming,
    unsigned now,const SteeringTables& tables,bool space,Rand&& random) {
    origin.x+=int(incoming[6])*5000/16384;
    origin.z+=int(incoming[8])*5000/16384;
    origin.x+=int(random())*4000/32763-2000;
    origin.z+=int(random())*4000/32763-2000;
    auto append=[&](int model,int frames,int duration,int delay,int from,int to,
                    std::array<int,3> velocity={},bool budget=true) {
        MeshEffect e;e.origin=origin;e.model=model;e.duration=duration;e.delay=delay;
        e.start_scale=from;e.end_scale=to;e.start=e.last=now;e.velocity=velocity;e.budgeted=budget;
        if(frames>1)for(int k=0;k<frames;++k)e.frames.push_back(model+k);
        e.alpha=model>=4942 && model<=4969;
        if(!budget || std::count_if(effects.begin(),effects.end(),[](const MeshEffect& x){return x.budgeted;})<35)
            effects.push_back(e);
    };
    append(4957,13,1000+(random()&200),0,256,1012);
    append(4942,15,1112,random()%50,456,1056);
    std::array<int,3> right{},up{},forward{};
    for(int axis=0;axis<3;++axis) {
        right[axis]=int(basis[axis])*1200>>14;up[axis]=int(basis[axis+3])*1200>>14;
        forward[axis]=int(basis[axis+6])*500>>14;
    }
    for(auto signs:std::array<std::array<int,2>,4>{{{1,1},{-1,-1},{-1,1},{1,-1}}}) {
        std::array<int,3> velocity{};
        for(int axis=0;axis<3;++axis)velocity[axis]=right[axis]*signs[0]+up[axis]*signs[1];
        append(4942,15,964,150,356,412,velocity);
    }
    for(int k=1;k<=5;++k) {
        std::array<int,3> velocity{};for(int axis=0;axis<3;++axis)velocity[axis]=forward[axis]*k;
        append(4942,15,1064,50+(k-1)*100,412,156,velocity);
    }
    append(4972,1,1100,0,1100,4,{},false);
    effects.back().use_basis=true;effects.back().basis=basis;
    origin.x+=int(basis[6])*1000>>14;origin.y+=int(basis[7])*1000>>14;origin.z+=int(basis[8])*1000>>14;
    radial_smoke_effects(effects,origin,basis,now,300,tables,space,random);
}
}
