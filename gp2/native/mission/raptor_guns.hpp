#pragma once
#include "vehicle_raptor.hpp"
#include "steering_duel.hpp"
namespace woj::mission {
// 80020748 clears bit 3 permanently when any diagonal stops being
// unity. Small turns can retain that bit with nonzero off-diagonals.
inline void raptor_mount_update(RaptorMotion& m,const SteeringTables& t,const steering::Matrix& body) {
    if(body[0]!=16384 || body[4]!=16384 || body[8]!=16384)m.npc_body_identity=false;
    if(t.cosine(m.aim)!=16384)m.head_identity=false;
}
inline steering::Vector raptor_muzzle(const SteeringTables& t,steering::Vector position,steering::Vector fraction,
        const steering::Matrix& body,steering::Vector head_position,int aim,bool secondary,
        bool body_identity=false,bool head_identity=false,steering::Matrix* barrel=nullptr) {
    // 80020198 copies an identity child's parent matrix. 800202b0
    // separately skips rotating offsets under a world-identity parent.
    const auto head=steering::euler(t,0,aim,0);
    steering::Matrix basis;
    if(head_identity)basis=body;
    else if(body_identity)basis=head;
    else for(int r=0;r<3;++r)for(int c=0;c<3;++c) {
        int sum=0;for(int k=0;k<3;++k)sum+=head[r*3+k]*body[k*3+c];
        basis[r*3+c]=std::int16_t(sum>>14);
    }
    if(barrel)*barrel=basis;
    const steering::Vector muzzle{secondary?1114:-1114,1059,387};
    for(int c=0;c<3;++c) {
        std::int64_t value=std::int64_t(position[c])*256+fraction[c];
        if(body_identity)value+=std::int64_t(head_position[c])*256;
        else for(int r=0;r<3;++r)value+=(std::int64_t(head_position[r])*256*body[r*3+c])>>14;
        if(body_identity && head_identity)value+=std::int64_t(muzzle[c])*256;
        else for(int r=0;r<3;++r)value+=(std::int64_t(muzzle[r])*256*basis[r*3+c])>>14;
        position[c]=int(value>>8);
    }
    return position;
}
inline unsigned raptor_fire(const SteeringTables& t,RaptorMotion& m,steering::Guns& guns,
        steering::Vector delta,int now,unsigned spent,unsigned& seed,const std::function<bool()>& clear,
        const steering::GunEmitter& emit) {
    if(spent==((guns.profile>>18)&1023) || now<guns.ready_at)return 0;
    if(std::abs(delta[0])+std::abs(delta[1])+std::abs(delta[2])>=100000){if(m.direction_mode==1)m.direction_mode=2;return 0;}
    if(!clear())return 0;
    const int desired=t.polar(delta[2],delta[0]).angle;
    const bool aligned=std::abs(m.heading-desired)<500;
    const int error=std::int16_t(m.heading-desired);m.direction_mode=1;
    m.heading=std::abs(error)<384?desired:std::int16_t(m.heading+(error<0?384:-384));
    if(!aligned)return 0;
    const int horizontal=t.root(unsigned(delta[0])*delta[0]+unsigned(delta[2])*delta[2]);
    const int pitch=t.polar(horizontal,std::abs(delta[1])).angle*(delta[1]<0?-1:1);
    const int error_pitch=m.aim+pitch;
    if(std::abs(error_pitch)<256)m.aim=-pitch;
    else m.aim=std::clamp(std::int16_t(m.aim+(error_pitch<0?256:-256)),std::int16_t(-8192),std::int16_t(8192));
    int interval=guns.skill==1?500:guns.skill==2?400:300;
    if((guns.mounts[0]&252)==56 || (guns.mounts[0]&252)==60)interval*=7;
    unsigned result=0;
    for(int i=0;i<3;++i) {
        if(!(spent&(1u<<i)) && (steering::next_random(seed)&1023)>800 && (guns.mounts[i]&252) &&
           emit({guns.next_mount,guns.skill,0,guns.mounts[i],true})) {
            result|=1u<<i;guns.ready_at=now+interval;guns.next_mount^=1;
        }
    }
    return result;
}
}
