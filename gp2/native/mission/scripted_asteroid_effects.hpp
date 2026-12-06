#pragma once
#include "smoke_effects.hpp"
namespace woj::mission {
// MAING80062a14, called with the zero-angle tuple by CFT238/263 lethal dispatch.
// The callback has no sound or prior-visibility gate. Keep the two original RNG
// streams distinct: two game draws, constructor variation and smoke effect draws.
template<class GameRand,class EffectRand> void scripted_asteroid_effects(
    std::vector<MeshEffect>& effects,Vec3 origin,unsigned now,const SteeringTables& tables,
    GameRand&& game_random,EffectRand&& effect_random,unsigned other_budgeted=0) {
    constexpr steering::Matrix identity={16384,0,0,0,16384,0,0,0,16384};
    bool alternate=false;
    auto admitted=[&] {return other_budgeted+std::count_if(effects.begin(),effects.end(),
        [](const MeshEffect& e){return e.budgeted;})<35;};
    auto add=[&](int model,int frames,int life,int delay,int from,int to,steering::Vector velocity={},bool reset_fire=false) {
        if(reset_fire)alternate=false;
        if(!admitted())return;
        MeshEffect e;e.origin=origin;e.start=e.last=now;e.model=model;e.duration=life;
        e.delay=delay;e.start_scale=from;e.end_scale=to;e.velocity=velocity;
        e.budgeted=true;e.basis=identity;e.use_basis=true;e.alpha=frames>1;
        if(model==4942)choose_fire_animation(e,alternate,effect_random);
        if(e.frames.empty() && frames>1)for(int n=0;n<frames;++n)e.frames.push_back(model+n);
        // Constructor's direction comes from current scale, not numeric bound order.
        if((model==4942 && from==156) || model==4972)std::swap(e.start_scale,e.end_scale);
        if(e.model==4881)e.end_scale>>=5;
        if(model==4972)e.basis={16384,0,0,0,0,16384,0,-16384,0};
        effects.push_back(std::move(e));
    };
    add(4957,13,1000+(game_random()&200),0,256,1012);
    add(4942,15,1112,game_random()%50,456,1056,{},true);
    constexpr steering::Vector motion[]={{2200,0,2200},{-2200,0,-2200},{-2200,0,2200},
      {2200,0,-2200},{2700,500,500},{-2700,-500,-500},{500,500,2700},{-500,-500,-2700}};
    for(int n=0;n<8;++n)add(4942,15,1064,150,356,412,motion[n],n==0);
    for(int n=0;n<5;++n)add(4942,15,1064,50+n*100,156,412,{0,-500*(n+1),0},n==0);
    add(4972,1,1500,0,4,1100);
    // Each orbital68410 call mutates the same descriptor basis. Calls accumulate
    // rotations and use heights0,1000,2000,3000,4000; its strength is unused here.
    steering::Matrix smoke_basis={16384,0,0,0,0,-16384,0,16384,0};
    for(int n=0;n<5;++n) {
        smoke_basis=effect_rotate(tables,smoke_basis,0,std::int16_t(13000-int(effect_random())%26000-32768));
        smoke_basis=effect_rotate(tables,smoke_basis,1,std::int16_t(13000-int(effect_random())%26000));
        if(!admitted())continue;
        MeshEffect e;e.origin=origin;e.origin.y+=n*1000;e.start=e.last=now;e.model=4901;
        e.duration=1000;e.start_scale=16;e.end_scale=60000;e.budgeted=true;
        e.fade=true;e.fade_rgb={70,70,70};e.use_basis=true;e.basis=smoke_basis;
        effects.push_back(e);
    }
}
}
