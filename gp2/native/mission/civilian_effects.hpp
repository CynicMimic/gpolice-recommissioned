#pragma once
#include "destruction_effects.hpp"
#include "fragments.hpp"

namespace woj::mission {
// GP3DGR800bc2f4 and 800bbd44, with MAING80062710/80068818. These
// descriptors belong to civilian cars, not the larger aircraft/Orion blast.
inline MeshEffect civilian_layer(Vec3 at,steering::Vector drift,unsigned now,
    int model,int frames,int life,int delay,int from,int to,bool budgeted=false) {
    MeshEffect e;e.origin=at;e.velocity=drift;e.start=e.last=now;e.model=model;
    e.duration=life;e.delay=delay;e.start_scale=from;e.end_scale=to;e.budgeted=budgeted;
    e.alpha=model>=4942 && model<=4969;e.use_basis=true;
    e.basis={16384,0,0,0,16384,0,0,0,16384};
    if(frames>1)for(int i=0;i<frames;++i)e.frames.push_back(model==5091?model:model+i);
    return e;
}
inline void append_civilian_layer(std::vector<MeshEffect>& effects,MeshEffect e) {
    if(!e.budgeted || std::count_if(effects.begin(),effects.end(),[](const auto& x){return x.budgeted;})<35)
        effects.push_back(std::move(e));
}
// The caller emits family1 sparks first. Keep this helper independently
// comparable with the original emitter's descriptor stream and RNG draws.
inline void civilian_burst_layers(std::vector<MeshEffect>& effects,Vec3 at,
    steering::Vector velocity,unsigned now,unsigned& seed) {
    auto drift=velocity;for(auto& v:drift)v/=2;
    auto smoke=civilian_layer(at,drift,now,5091,21,1000,300,16,1500);
    smoke.basis={16384,0,0,0,0,-16384,0,16384,0};
    append_civilian_layer(effects,smoke);
    destruction_sheets(effects,at,drift,now);
    append_civilian_layer(effects,civilian_layer(at,drift,now,4978,1,1300,0,1100,4));
    const int size=steering::next_random(seed)%156;
    append_civilian_layer(effects,civilian_layer(at,drift,now,4942,15,1000,100,256+size,512+size));
    static constexpr int signs[4][3]={{1,1,1},{1,1,-1},{1,-1,-1},{-1,-1,-1}};
    static constexpr int delays[]={200,350,500,650};
    for(int n=0;n<4;++n) {
        Vec3 p=at;double* axes[]={&p.x,&p.y,&p.z};
        for(int j=0;j<3;++j)*axes[j]+=signs[n][j]*(steering::next_random(seed)&4095);
        const int extra=n==3?0:steering::next_random(seed)%128;
        append_civilian_layer(effects,civilian_layer(p,drift,now,4942,15,1000,delays[n],256+extra,512+extra));
    }
    append_civilian_layer(effects,civilian_layer(at,drift,now,4957,13,900,120,500,700));
}
inline void civilian_ground_layers(std::vector<MeshEffect>& effects,Vec3 at,unsigned now,unsigned& seed) {
    // 80062710 fills two discarded descriptors, consuming both random draws.
    steering::next_random(seed);steering::next_random(seed);
    for(int i=0;i<3;++i)
        append_civilian_layer(effects,civilian_layer(at,{0,300*(i+1),0},now,4942,15,1064,100*i,256,156,true));
    auto ring=civilian_layer(at,{},now,4972,1,1100,0,1100,4);
    ring.basis={16384,0,0,0,0,-16384,0,16384,0};append_civilian_layer(effects,ring);
    // Nested 80068818, strength0: two warm rotating sheets, above and behind
    // the original world-aligned plane. No invented point light or screen flash.
    at.y+=1000;at.z-=1200;
    for(int i=0;i<2;++i) {
        auto e=civilian_layer(at,{},now,4909,1,1200,0,i?80:100,i?450:600);
        e.basis=ring.basis;e.fade=true;e.fade_rgb=i?std::array<int,3>{70,50,20}:std::array<int,3>{50,20,0};
        e.angular_xyz[2]=i?40480:20480;append_civilian_layer(effects,e);
    }
}
// 800bbd44's type17 civilian shell. The effect constructor's 0x100 selects
// 80064774 at expiry; the same callback already handles authored fragments.
inline Fragment civilian_wreck(const SteeringTables& tables,int model,
    steering::Vector at,steering::Vector velocity,int yaw,int now,unsigned& seed,
    int blast_damage=0,steering::Vector blast_origin={}) {
    Fragment f;f.model=model;f.position=at;f.velocity=velocity;f.last_motion=now;
    f.whole=true;f.primary=true;f.basis=steering::heading_matrix(tables,yaw);
    int life;
    if(blast_damage && blast_damage!=200) {
        // 800baf0c: blast-source displacement rather than inherited road speed.
        steering::Vector delta{};for(int j=0;j<3;++j)delta[j]=at[j]-blast_origin[j];
        const auto direction=steering::normalized(tables,delta);
        int speed;
        if(blast_damage==5000) {
            speed=3000+steering::next_random(seed)%2000;
            // 80021394 is the cheap sum-of-two-largest + quarter-smallest
            // metric, not the square-root length used to normalize direction.
            const int x=std::abs(delta[0]),y=std::abs(delta[1]),z=std::abs(delta[2]);
            const int least=std::min({x,y,z}),distance=x+y+z-least+(least>>2);
            speed=distance<=240000?speed-(speed/2)*distance/240000:0;
        } else speed=steering::next_random(seed)%400;
        for(int j=0;j<3;++j)f.velocity[j]=int(direction[j])*speed>>14;
        f.velocity[1]+=(blast_damage==5000?2000:2500)+int(steering::next_random(seed)%2000);
        if(blast_damage==5000) {
            life=3000+steering::next_random(seed)%2000;
            f.return_breakup=true;f.return_height=at[1];f.return_velocity=f.velocity[1];
        } else if(steering::next_random(seed)&1)life=900+steering::next_random(seed)%800;
        else life=150+steering::next_random(seed)%300;
    } else {
        f.velocity[1]+=2000+int(steering::next_random(seed)%1700);
        if(steering::next_random(seed)&1)life=700+steering::next_random(seed)%500;
        else {life=50+steering::next_random(seed)%300;f.velocity[1]=500+steering::next_random(seed)%1000;}
    }
    f.deadline=now+life;f.spin.active=true;f.spin.gravity=true;
    f.spin.angles={0,std::int16_t(yaw),0};f.spin.previous_field=f.spin.last_spin=now;
    f.spin.rates[0]=(int(steering::next_random(seed)%70000)-35000)/1024;
    f.spin.rates[1]=(int(steering::next_random(seed)%160000)-80000)/1024;
    f.spin.rates[2]=(int(steering::next_random(seed)%32768)-16384)/1024;
    return f;
}
}
