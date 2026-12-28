#pragma once
#include <cstdint>
#include <algorithm>
#include "steering.hpp"

namespace woj::mission {
struct TurretAim { int yaw=0,pitch=0,range=0; };
struct TurretMount { steering::Vector position{},pivot{}; steering::Matrix basis{}; };
inline TurretMount paired_turret_mount(const SteeringTables& t,steering::Vector origin,
                                      const steering::Matrix& parent,int yaw,int pitch,bool secondary) {
    using FixedPosition=std::array<std::int64_t,3>;
    auto translate=[](steering::Vector v,const steering::Matrix& m,FixedPosition at) {
        for(int c=0;c<3;++c) {
            std::int64_t sum=0;
            for(int r=0;r<3;++r)sum+=(std::int64_t(v[r])*256*m[3*r+c])>>14;
            at[c]+=sum;
        }
        return at;
    };
    auto compose=[](const steering::Matrix& local,const steering::Matrix& outer) {
        steering::Matrix out;
        for(int r=0;r<3;++r)for(int c=0;c<3;++c) {
            int sum=0;
            for(int k=0;k<3;++k)sum+=local[r*3+k]*outer[k*3+c];
            out[r*3+c]=std::int16_t(sum>>14);
        }
        return out;
    };
    const FixedPosition fixed{std::int64_t(origin[0])*256,std::int64_t(origin[1])*256,std::int64_t(origin[2])*256};
    const auto base=translate({0,-112,1228},parent,fixed);
    const auto rotation=compose(steering::heading_matrix(t,yaw),parent);
    const auto pivot=translate({secondary?-2457:2457,1221,-819},rotation,base);
    const auto basis=compose(steering::euler(t,0,pitch,0),rotation);
    const auto muzzle=translate({secondary?-201:201,0,3435},basis,pivot);
    return {{int(muzzle[0]>>8),int(muzzle[1]>>8),int(muzzle[2]>>8)},
            {int(pivot[0]>>8),int(pivot[1]>>8),int(pivot[2]>>8)},basis};
}
inline TurretAim paired_turret_aim(const SteeringTables& t,steering::Vector pivot,
                                  steering::Vector target,steering::Vector raw_velocity,int parent_heading) {
    steering::Vector delta;
    for(int i=0;i<3;++i)delta[i]=target[i]+(raw_velocity[i]>>8)*750-pivot[i];
    if(std::abs(delta[0])+std::abs(delta[1]/4)+std::abs(delta[2])>119999)return {};
    const auto horizontal=t.polar(delta[0],delta[2]);
    const auto vertical=t.polar(horizontal.radius,-delta[1]);
    return {std::int16_t(16384-horizontal.angle-parent_heading),
            std::clamp(int(std::int16_t(vertical.angle)),-15000,3000),vertical.radius};
}
// MAING 800ae408, turret table row8: paired laser mount. The target selector
// supplies original local target angles/range; this state owns the 750-clock
// aiming and six-on/two-off firing cycle after target acquisition.
struct PairedLaserTurret {
    int yaw=0,pitch=0,yaw_rate=0,pitch_rate=0;
    int burst=0,search_delay=3000;
    bool release_target=false;
    static constexpr int period=750;
    // The row 8 child still traverses while waiting for a parent to
    // supply a target. 800aec78..800aee50 also resets its search delay.
    void search(int elapsed,unsigned& seed) {
        release_target=false;
        yaw=std::int16_t(yaw+yaw_rate*elapsed);
        pitch=std::int16_t(pitch+pitch_rate*elapsed);
        if(search_delay>0) {search_delay-=period;return;}
        search_delay=3000;
        const int desired=steering::next_random(seed)%18000-15000;
        yaw_rate=steering::next_random(seed)%100-50;
        pitch_rate=(desired-pitch)/3000;
    }
    int update(int elapsed,int target_yaw,int target_pitch,int range) {
        release_target=false;
        if(!elapsed)return 0;
        yaw=std::int16_t(yaw+yaw_rate*elapsed);
        pitch=std::int16_t(pitch+pitch_rate*elapsed);
        if(!range) {
            yaw_rate=pitch_rate=0;
            release_target=true;
            return 0;
        }
        int difference=target_yaw-yaw;
        if(difference>32768)difference-=65536;
        else if(difference< -32768)difference+=65536;
        yaw_rate=std::int16_t(difference/period);
        pitch_rate=std::int16_t((target_pitch-pitch)/period);
        if(range>119999) {
            search_delay-=period;
            if(search_delay< -3000) {
                release_target=true;
                yaw_rate=pitch_rate=0;
            }
            return 0;
        }
        const int shot=burst<6 ? (burst&1 ? 10 : 16) : 0;
        burst=(burst+1)%8;
        return shot;
    }
};
}
