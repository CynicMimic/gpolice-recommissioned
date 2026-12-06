#pragma once
#include "steering.hpp"
#include "infantry.hpp"
#include <algorithm>

namespace woj::mission::steering {
struct GroundMotion {
    int speed=0,cruise=0,maximum=0,yaw=0,roll=0,pitch=0;
    int clearance=0,peak_speed=0;
    unsigned obstacles=0;
    bool grounded=false;
    Vector velocity{};
    Matrix orientation{};
    void update(const SteeringTables& t,Vector delta,bool target,bool turret,int stop_range,
                int ground_distance,Vector normal,unsigned blocked,int avoidance_weight,
                Infantry* infantry=nullptr,unsigned* seed=nullptr,Vector landing={}) {
        const int turn_limit=infantry?1024+next_random(*seed)%512:256;
        auto toward=[](int angle,int goal,int step) {
            const unsigned old=std::uint16_t(angle),next=std::uint16_t(goal);
            unsigned distance=old>next?old-next:next-old;
            if(distance>32768)distance=65536-distance;
            return std::int16_t(angle+(((old+distance)&65535)==next?1:-1)*std::min(int(distance),step));
        };
        if(grounded && ground_distance>=0) {
            const auto inverse=heading_matrix(t,-yaw);
            Vector local{};
            for(int i=0;i<3;++i)local[i]=std::int16_t((normal[0]*inverse[i]+normal[1]*inverse[i+3]+normal[2]*inverse[i+6])>>14);
            roll=toward(roll,t.polar(local[1],-local[0]).angle,100);
            pitch=toward(pitch,t.polar(local[1],local[2]).angle,100);
        }
        const int dx=std::abs(delta[0]),dz=std::abs(delta[2]);
        const int range=std::max(dx,dz)+(std::min(dx,dz)>>1);
        if(!target)speed=0;
        else if(range>stop_range) {
            if(speed<cruise) {
                speed=infantry?std::min(cruise,speed+100):speed+1000;
                if(infantry && !infantry->jump_velocity && range>65535)infantry->jump(speed,*seed);
            } else speed=cruise;
        }
        else speed=speed<1001?0:speed-1000;
        if(infantry) {
            if(infantry->jumping)infantry->airborne(speed,range<65535,landing,*seed);
            if(infantry->immobilized || (infantry->recovery<10 && infantry->has_enemy))speed=0;
            if(infantry->blocked) {speed=0;infantry->jump_velocity=0;}
        }
        if(speed>0) {
            const unsigned previous=obstacles;obstacles=blocked;
            int turn=0;
            if(blocked&31) {
                avoidance_weight=int(std::min(230u,unsigned(avoidance_weight)));
                if(blocked&1) {
                    if(blocked&256)turn=-(turn_limit*avoidance_weight/230);
                    if(blocked&512)turn+=turn_limit*avoidance_weight/230;
                }
            } else {
                turn=std::int16_t(t.polar(delta[2],delta[0]).angle-yaw);
                if(previous&768)turn/=4;
            }
            turn=std::clamp(turn,turret?-500:-turn_limit,turret?500:turn_limit);
            yaw=std::int16_t(yaw+turn);
            cruise=turn?std::max(maximum>>2,cruise-1):std::min(maximum,cruise+1);
        }
        orientation=euler(t,roll,pitch,yaw);
        if(ground_distance<0)return;
        auto transform=[](const Matrix& m,Vector v,bool world) {
            Vector out{};
            for(int i=0;i<3;++i)for(int j=0;j<3;++j)
                out[i]+=int((std::int64_t(v[j])*m[world?3*j+i:3*i+j])>>14);
            return out;
        };
        auto local=transform(orientation,velocity,false);local[0]=0;
        if(grounded)local[2]+=std::clamp(speed-local[2],-1000,1000);
        auto result=transform(orientation,local,true);
        const int falling=result[1]-100;
        grounded=true;
        const int gap=ground_distance-clearance;
        result[1]=-gap;
        if(gap>499) {grounded=false;result[1]=falling;}
        else if(!gap)result[1]=1;
        if(infantry && infantry->jump_velocity)result[1]=infantry->jump_velocity;
        velocity=result;
        peak_speed=std::max(peak_speed,distance(velocity));
    }
};
}
