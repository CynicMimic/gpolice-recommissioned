#pragma once
#include "vehicle_turret.hpp"
#include "placed_turret.hpp"
#include <array>

namespace woj::mission {
struct GroundTurretSpec {
    int row=0,hierarchy=0,tree=0;
    steering::Vector attachment{},pivot[2]{},muzzle[2]{};
    int interval=0;
    steering::Vector aim_pivot{};
    int period() const {return interval?interval:placed_turret_rows.at(row).period;}
    unsigned flags() const {return placed_turret_rows.at(row).flags;}
    bool rotating() const {return flags()&16;}
};
inline std::array<GroundTurretSpec,2> ground_turrets(int type,unsigned profile=0,
                                                   const SteeringTables* tables=nullptr,int hierarchy=0) {
    GroundTurretSpec a,b;
    const int family=profile?((profile>>4)&15):type==122?13:type==124?14:type==116?10:type==239?15:
        (type==140 || type==160)?3:(type==139 || type==159)?4:0;
    if(family==3 || family==13) {
        const bool alternate=family==13;
        a={4,alternate?4273:1615,alternate?4274:1616,
           type==160?steering::Vector{0,2099,-849}:type==122?steering::Vector{174,625,174}:steering::Vector{175,625,175},
           {{-449,alternate?300:299,0},{449,300,0}},{{-150,250,850},{-150,250,850}}};
    } else if(family==4 || family==14) {
        const bool alternate=family==14;
        a={5,alternate?4295:1618,alternate?4296:1619,
           type==159?steering::Vector{0,2099,-849}:type==124?steering::Vector{174,625,174}:steering::Vector{175,625,175},
           {{0,450,alternate?-300:-299},{0,450,alternate?-300:-299}},
           {{-200,200,alternate?949:950},{200,200,alternate?949:950}}};
    } else if(family==10) {
        a={10,1624,1625,{0,0,1228},{{1228,2048,-819},{}},{{188,0,4915},{}}};
    } else if(family==15) {
        a={17,4378,4379,{3068,-519,-3949},{{},{}},{{728,269,9660},{1687,-2034,5322}}};
        b={17,4376,4377,{-3068,-519,-3949},{{},{}},{{-747,258,9667},{-1688,-2026,5311}}};
    }
    if(tables) {
        if(auto it=tables->mounts.find({hierarchy,10});it!=tables->mounts.end())a.attachment=it->second.position;
        if(auto it=tables->mounts.find({hierarchy,11});it!=tables->mounts.end())b.attachment=it->second.position;
    }
    return {a,b};
}
inline GroundTurretSpec placed_turret_spec(int type,int hierarchy,int tree,const SteeringTables* tables) {
    GroundTurretSpec spec;spec.row=placed_turret_row(type);spec.hierarchy=hierarchy;spec.tree=tree;
    if(!tables || spec.row<0)return spec;
    if(!spec.rotating()) {
        if(spec.row==19)return spec; // This row uses the root transform as its muzzle.
        const auto muzzle=tables->mounts.find({hierarchy,0});
        if(muzzle==tables->mounts.end())spec.hierarchy=0;else spec.muzzle[0]=muzzle->second.position;
        return spec;
    }
    const auto yaw=tables->mounts.find({hierarchy,12}),pitch=tables->mounts.find({hierarchy,13});
    if(yaw==tables->mounts.end() || pitch==tables->mounts.end()){spec.hierarchy=0;return spec;}
    spec.attachment=yaw->second.position;
    for(int k=0;k<3;++k)spec.aim_pivot[k]=pitch->second.position[k]-spec.attachment[k];
    for(int i=0;i<2;++i) {
        const auto muzzle=tables->mounts.find({hierarchy,i});if(muzzle==tables->mounts.end())continue;
        const int slot=muzzle->second.rotating_parent==0x10024?14:13;
        const auto pivot=tables->mounts.find({hierarchy,slot});if(pivot==tables->mounts.end())continue;
        for(int k=0;k<3;++k) {
            spec.pivot[i][k]=pivot->second.position[k]-spec.attachment[k];
            spec.muzzle[i][k]=muzzle->second.position[k]-pivot->second.position[k];
        }
    }
    return spec;
}
inline bool placed_turret_rotating(int row) {
    return row==0 || row==1 || row==6 || row==7 || row==11 || row==12 || row==13 || row==14 || row==15;
}
inline bool placed_turret_supported(int row) {return placed_turret_rotating(row) || row==2 || row==3 || row==19 || row==20;}
inline TurretMount ground_turret_mount(const SteeringTables& t,const GroundTurretSpec& spec,
    steering::Vector origin,const steering::Matrix& parent,int yaw,int pitch,bool secondary,
    steering::Vector fraction={}) {
    using V=std::array<std::int64_t,3>;
    auto translate=[](steering::Vector v,const steering::Matrix& m,V at) {
        for(int c=0;c<3;++c)for(int r=0;r<3;++r)at[c]+=(std::int64_t(v[r])*256*m[3*r+c])>>14;
        return at;
    };
    auto compose=[](const steering::Matrix& a,const steering::Matrix& b) {
        steering::Matrix out;for(int r=0;r<3;++r)for(int c=0;c<3;++c) {
            int sum=0;for(int k=0;k<3;++k)sum+=a[3*r+k]*b[3*k+c];out[3*r+c]=std::int16_t(sum>>14);
        }return out;
    };
    // 800202b0 adds the parent's low eight bits at each attachment.
    const V fixed{std::int64_t(origin[0])*256+fraction[0],std::int64_t(origin[1])*256+fraction[1],
                  std::int64_t(origin[2])*256+fraction[2]};
    const auto base=translate(spec.attachment,parent,fixed);
    const auto rotation=spec.rotating()?compose(steering::heading_matrix(t,yaw),parent):parent;
    const auto pivot=translate(spec.pivot[secondary],rotation,base);
    const auto basis=compose(steering::euler(t,0,pitch,0),rotation);
    const auto muzzle=translate(spec.muzzle[secondary],basis,pivot);
    return {{int(muzzle[0]>>8),int(muzzle[1]>>8),int(muzzle[2]>>8)},
            {int(pivot[0]>>8),int(pivot[1]>>8),int(pivot[2]>>8)},basis};
}
inline TurretAim ground_turret_aim(const SteeringTables& t,const GroundTurretSpec& spec,
    steering::Vector pivot,steering::Vector target,steering::Vector velocity,int parent_heading) {
    steering::Vector delta;for(int i=0;i<3;++i)delta[i]=target[i]+(velocity[i]>>8)*spec.period()-pivot[i];
    if(std::abs(delta[0])+std::abs(delta[1]/4)+std::abs(delta[2])>119999)return {};
    const auto horizontal=t.polar(delta[0],delta[2]);const auto vertical=t.polar(horizontal.radius,-delta[1]);
    const int upper=(spec.flags()&0x1000)?10000:(spec.flags()&0x200)?3000:0;
    return {std::int16_t(16384-horizontal.angle-parent_heading),
            std::clamp(int(std::int16_t(vertical.angle)),-15000,upper),vertical.radius};
}
inline TurretAim placed_turret_fixed_aim(const SteeringTables& t,const GroundTurretSpec& spec,
    steering::Vector origin,steering::Vector target,steering::Vector velocity,int heading,bool orbital,unsigned& seed) {
    steering::Vector delta;for(int i=0;i<3;++i)delta[i]=target[i]+(velocity[i]>>8)*spec.period()-origin[i];
    if(spec.row==2 && orbital) {
        const int travel=std::max(1,(std::abs(delta[0])+std::abs(delta[1])+std::abs(delta[2]))*1000/31250000)*256;
        for(int i=0;i<3;++i)delta[i]=target[i]+velocity[i]*10000/travel-origin[i];
    }
    const int distance=spec.row==19?(std::abs(delta[0])+std::abs(delta[1])+std::abs(delta[2]))/2:
        spec.row==2 && orbital?(std::abs(delta[0])+std::abs(delta[1])+std::abs(delta[2]))/6:
        std::abs(delta[0])+std::abs(delta[1]/4)+std::abs(delta[2]);
    if(distance>=120000)return {};
    const auto horizontal=t.polar(delta[0],delta[2]),vertical=t.polar(horizontal.radius,-delta[1]);
    int yaw=std::int16_t(16384-horizontal.angle),pitch=std::int16_t(vertical.angle),range=vertical.radius;
    if(spec.row==19) {
        pitch=std::int16_t(pitch-200+steering::next_random(seed)%400);
        yaw=std::int16_t(yaw-heading);yaw=std::int16_t(yaw-200+steering::next_random(seed)%400);
        return {std::int16_t(yaw+heading),std::clamp(pitch,-16384,16384),range>>1};
    }
    const auto direction=steering::normalized(t,delta);const auto basis=steering::heading_matrix(t,heading);
    const int axis=(spec.flags()&0x80)?6:3;
    const int dot=std::int16_t((direction[0]*basis[axis]+direction[1]*basis[axis+1]+direction[2]*basis[axis+2])>>14);
    if(dot<=0)return {};
    if(spec.flags()&0x80)pitch=std::clamp(pitch,-16384,16384);else pitch=std::min(pitch,0);
    return {yaw,pitch,spec.row==2 && orbital?range/6:range};
}
struct GroundTurret {
    int yaw=0,pitch=-15000,yaw_rate=0,pitch_rate=0,body_pitch=0;
    int burst=1,search_delay=0,last=0,next=0,target=-1;
    bool initialized=false,release_target=false,fired_at_target=false;
    std::uint64_t schedule_order=0;
    int binding_clock=-1;
    // 800ae408 acquired-target and unsuccessful-search branches. Target
    // selection itself is supplied separately by the actor's combat order.
    int update(const GroundTurretSpec& spec,int elapsed,const TurretAim& aim,bool acquired,unsigned& seed,bool newly_acquired=false,
               bool* report_attack=nullptr) {
        if(report_attack)*report_attack=false;
        release_target=false;if(!elapsed)return -1;
        const unsigned flags=spec.flags()>>4;const int period=spec.period();
        if(spec.row==15 && (!acquired || newly_acquired))pitch_rate=0;
        if(flags&1) {yaw=std::int16_t(yaw+yaw_rate*elapsed);pitch=std::int16_t(pitch+pitch_rate*elapsed);}
        if(newly_acquired){search_delay=3000;if(flags&1)yaw_rate=pitch_rate=0;return -1;}
        if(!acquired) {
            if(search_delay>0)search_delay-=period;
            else {
                search_delay=3000;
                if(flags&1) {
                    const int range=(flags&256)?25000:(flags&32)?18000:15000;
                    const int desired=int(steering::next_random(seed)%range)-15000;
                    if(spec.row==15) {
                        if(yaw>0)yaw_rate=-2;else if(yaw<0)yaw_rate=2;
                        if(std::abs(yaw)<16)yaw_rate=0;
                        if(pitch>0)pitch-=1000;else if(pitch<0)pitch+=1000;
                        if(std::abs(pitch)<2000)pitch=0;
                        return -1;
                    }
                    yaw_rate=std::int16_t(int(steering::next_random(seed)%100)-50);
                    pitch_rate=std::int16_t((desired-pitch)/3000);
                }
            }
            return -1;
        }
        if(!aim.range) {release_target=true;if(flags&1)yaw_rate=pitch_rate=0;return -1;}
        bool outside=false;
        if(flags&1) {
            outside=spec.row==15 && ((unsigned(yaw+16384)&65535)>32768);
            int difference=aim.yaw-yaw;if(difference>32768)difference-=65536;else if(difference< -32768)difference+=65536;
            yaw_rate=outside?(yaw>0?-256:256):std::int16_t(difference/period);
            if(outside)release_target=true;
            if(spec.row==15)yaw_rate=std::clamp(yaw_rate,-4,4);
            pitch_rate=std::int16_t((aim.pitch-pitch)/period);
        }
        if(flags&0x800)body_pitch=std::clamp(body_pitch+std::clamp(aim.pitch-body_pitch,-256,256),-15000,1024);
        if(aim.range>=120000 || outside) {
            search_delay-=period;if(search_delay< -3000){release_target=true;if(flags&1)yaw_rate=pitch_rate=0;}return -1;
        }
        // 800ae9c8 checks bit 0x200 before the burst selector. A
        // rest in the burst still reports a live target in range.
        if(report_attack)*report_attack=!(flags&32);
        int shot=-1;
        if(burst<6) {
            if(!(burst&1) && !(flags&16)) {if(flags&6)shot=1;}
            else shot=0;
        }
        burst=(flags&64)?(burst+3)%18:(burst+1)%8;
        return shot;
    }
};
}
