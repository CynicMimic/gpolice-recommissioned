#pragma once
#include "effects.hpp"
#include "steering.hpp"
#include <cmath>
namespace woj::mission {
// 8006d9c0/6dca4 emit a short muzzle flash for an NPC cannon or missile.
// The child controller af74c uses a blue missile flash and the laser helper64dd8.
inline void npc_muzzle_flash(std::vector<MeshEffect>& effects,FlightWeapon weapon,bool turret,Vec3 origin,
                             steering::Vector velocity,unsigned clock) {
    if(weapon==FlightWeapon::laser && !turret)return;
    MeshEffect flash;
    const bool blue=turret && weapon==FlightWeapon::missile;
    flash.origin=origin;flash.model=blue?4983:4978;flash.duration=120;
    flash.start_scale=blue?356:124;flash.end_scale=2;
    flash.start=flash.last=clock;
    if(turret && weapon==FlightWeapon::cannon)velocity={};
    if(weapon!=FlightWeapon::missile)for(auto& v:velocity)v/=2;
    flash.velocity=velocity;effects.push_back(flash);
}
// Ordinary cannon contact layers, MAING 800b177c (world) / 800b1f60
// (actor). The Corsair plasma branch and moving secondary sparks are separate.
inline void cannon_contact_effects(std::vector<MeshEffect>& effects,const FlightImpact& hit,unsigned now,bool player) {
    if(hit.weapon!=FlightWeapon::cannon || hit.expired || (player && hit.type==11))return;
    Vec3 normal=hit.normal;
    if(hit.actor_id>=0) {
        const double speed=std::sqrt(hit.velocity.x*hit.velocity.x+hit.velocity.y*hit.velocity.y+hit.velocity.z*hit.velocity.z);
        if(speed)normal={-hit.velocity.x/speed,-hit.velocity.y/speed,-hit.velocity.z/speed};
    }
    const bool actor=hit.actor_id>=0;
    const bool fast=hit.type>=17 && hit.type<=20;
    const int duration=actor?300:fast?200:600;
    effects.push_back({hit.position,actor?5020:5021,duration,128,2,now,false,false,0,0,normal});
    effects.push_back({hit.position,actor?4978:4972,actor?300:duration/2,164,2,now,false,false,0,0,normal});
}
// 80021990 consumes the collision plane's Q14 normal without normalizing it
// again. Plasma position jitter uses rows zero and two of this basis.
inline steering::Matrix cannon_contact_basis(const SteeringTables& tables,steering::Vector normal) {
    const int h=std::int16_t(tables.root(unsigned(normal[0]*normal[0]+normal[2]*normal[2])));
    if(h) {
        const int x=std::int16_t(normal[0]*16384/h),z=std::int16_t(normal[2]*16384/h);
        return {std::int16_t(z),0,std::int16_t(-x),std::int16_t((-normal[1]*x)>>14),std::int16_t(h),
                std::int16_t((-normal[1]*z)>>14),std::int16_t(normal[0]),std::int16_t(normal[1]),std::int16_t(normal[2])};
    }
    const auto vertical=std::int16_t(normal[1]>0?16384:-16384);
    return {16384,0,0,0,0,std::int16_t(-vertical),0,vertical,0};
}
// MAING800b177c/800b1f60. The player Corsair owns the original owner-byte2
// plasma branch. Other player actor contacts shed one target-drifting spark;
// an NPC cannon hitting the player uses the smaller version of that spark.
template<class Random>
inline void cannon_secondary_effects(std::vector<MeshEffect>& effects,const FlightImpact& hit,unsigned now,
                                     bool player,const steering::Matrix& basis,
                                     std::array<int,3> target_velocity,bool target_player,Random&& random,bool space=false) {
    if(hit.weapon!=FlightWeapon::cannon || hit.expired)return;
    const bool actor=hit.actor_id>=0,plasma=player && hit.type==11;
    // The actor callback chooses its occasional impact sound before particles.
    if(actor)random();
    if(!plasma && (!actor || (!player && !target_player)))return;
    MeshEffect e;e.origin=hit.position;e.start=e.last=now;e.gravity=!space;
    if(plasma) {
        e.model=actor?4970:5012;e.duration=actor?400:800;e.start_scale=actor?120:60;e.end_scale=10;
        e.budgeted=true;e.angular_velocity=actor?20480:0;
        if(actor) {
            e.origin.x+=int(random()%2000)-1000;
            e.origin.y+=int(random()%2000)-1000;
            e.origin.z+=int(random()%2000)-1000;
        } else {
            e.normal=hit.normal;
            for(int i=0;i<8;++i)e.frames.push_back(5012+i);
            for(int row:{0,2}) {
                const int offset=int(random()%2000)-1000;
                double* axes[]={&e.origin.x,&e.origin.y,&e.origin.z};
                for(int k=0;k<3;++k)*axes[k]+=int((std::int64_t(basis[row*3+k])*offset)>>14);
            }
        }
        e.velocity[0]=int(random()%2000)-1000;
        e.velocity[1]=4000-int(random()%3000);
        e.velocity[2]=int(random()%2000)-1000;
        // The constructor tests its 35-particle budget after descriptor RNG.
        if(std::count_if(effects.begin(),effects.end(),[](const MeshEffect& x){return x.budgeted;})>=35)return;
        e.rotation=std::int16_t((random()&65535)*4);
        e.reset_rotation_on_advance=actor;
    } else {
        e.model=5023;e.duration=target_player?1000:1400;e.start_scale=target_player?56:96;e.end_scale=target_player?4:8;
        e.velocity[0]=int(random()%4000)-2000+target_velocity[0]/2;
        e.velocity[1]=int(random()%2000)+target_velocity[1]/2;
        e.velocity[2]=int(random()%4000)-2000+target_velocity[2]/2;
    }
    effects.push_back(e);
}
template<class Random>
inline void cannon_impact_effects(std::vector<MeshEffect>& effects,const FlightImpact& hit,unsigned now,
                                  bool player,const steering::Matrix& basis,std::array<int,3> target_velocity,
                                  bool target_player,Random&& random,bool space=false) {
    const auto first=effects.size();
    cannon_contact_effects(effects,hit,now,player);
    if(hit.weapon==FlightWeapon::cannon && !hit.expired && hit.actor_id<0 && !(player && hit.type==11)) {
        // 800b1be8 chooses the sound;800b1c90/800b1d0c jitter only the
        // first world-contact layer. The second stays at the contact point.
        random();
        auto& e=effects[first];
        for(int row:{0,2}) {
            const int offset=int(random()%2000)-1000;
            double* axes[]={&e.origin.x,&e.origin.y,&e.origin.z};
            for(int k=0;k<3;++k)*axes[k]+=int((std::int64_t(basis[row*3+k])*offset)>>14);
        }
    }
    cannon_secondary_effects(effects,hit,now,player,basis,target_velocity,target_player,random,space);
}
}
