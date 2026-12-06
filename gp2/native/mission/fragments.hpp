#pragma once
#include "world.hpp"
#include "hierarchy.hpp"
#include <algorithm>
#include <cmath>

namespace woj::mission {
// MAING 86e2c + 5d9b0. Geometry effects deliberately have no physical or
// environment collider. Authored chunks split once, on their scheduler deadline.
struct Fragment {
    int model=0,key=0,group=0,deadline=0,last_motion=0;
    steering::Vector position{},fraction{},velocity{};
    steering::Matrix basis{16384,0,0,0,16384,0,0,0,16384};
    steering::Crash spin;
    bool primary=false,space=false,whole=false;
    int scenery_fall_at=-1; // Class-6 groups use delayed, lighter gravity.
    bool return_breakup=false;
    int return_height=0,return_velocity=0;
    Vec3 origin() const {return {double(position[0]),double(position[1]),double(position[2])};}
};
inline steering::Vector fragment_point(const steering::Vector& local,const steering::Matrix& basis,
                                       const steering::Vector& origin) {
    auto world=origin;
    for(int axis=0;axis<3;++axis)for(int k=0;k<3;++k)
        world[axis]+=int((std::int64_t(local[k])*basis[3*k+axis])>>14);
    return world;
}
inline int fragment_length(const SteeringTables& t,steering::Vector v) {
    unsigned bits=unsigned(std::abs(v[0])|std::abs(v[1])|std::abs(v[2]));int shift=0;
    while(bits>32767){bits>>=1;++shift;}
    unsigned sum=0;for(int n:v){const int a=n>>shift;sum+=unsigned(a*a);}
    return int(t.root(sum))<<shift;
}
struct FragmentLaunchProfile {int speed=3000,lifetime=2600,spin=49152;bool space=false;};
inline FragmentLaunchProfile aircraft_fragment_profile(int role,bool space=false) {
    return role==15?FragmentLaunchProfile{2400,2400,81920,space}:FragmentLaunchProfile{3000,2600,49152,space};
}
inline bool launch_fragment(Fragment& f,const SteeringTables& t,int model,int key,const FragmentGeometry& geometry,
    steering::Vector origin,const steering::Matrix& basis,steering::Vector blast,steering::Vector inherited,int now,unsigned& seed,bool admitted=true,FragmentLaunchProfile profile={}) {
    f={};f.model=model;f.key=key;f.group=geometry.group;f.primary=key>=65536;f.space=profile.space;
    f.position=fragment_point(geometry.centre,basis,origin);f.last_motion=now;
    steering::Vector radial{};for(int j=0;j<3;++j)radial[j]=f.position[j]-blast[j];
    int length=fragment_length(t,radial);if(profile.space)length/=4;if(!length)return false;
    const int speed=f.primary?profile.speed:2400;
    for(int j=0;j<3;++j) {
        int v=int(std::int64_t(radial[j])*speed/length)+inherited[j]+(j==1 && !profile.space?2700:0);
        const int step=v/16;
        if(step)v+=steering::next_random(seed)%step-((step+(v<0))>>1);
        f.velocity[j]=v;
    }
    int duration=f.primary?((steering::next_random(seed)*(profile.lifetime/2))>>15)+profile.lifetime/4:2400;
    steering::Vector raw_rates{};
    raw_rates[1]=steering::next_random(seed)%(f.primary?profile.spin:49152)-(f.primary?profile.spin:49152)/2;
    raw_rates[0]=steering::next_random(seed)%(f.primary?profile.spin:49152)-(f.primary?profile.spin:49152)/2;
    raw_rates[2]=steering::next_random(seed)%(f.primary?profile.spin:49152)-(f.primary?profile.spin:49152)/2;
    f.spin.angles={0,std::int16_t(16384-t.polar(basis[6],basis[8]).angle),0};
    const int extra=steering::next_random(seed)%(duration/4);if(extra>0)duration+=extra;
    if(!admitted)return false;
    f.deadline=now+duration;f.spin.active=true;f.spin.gravity=true;
    f.spin.previous_field=f.spin.last_spin=now;
    if(f.primary) {
        f.velocity[0]/=8;f.velocity[1]=(f.velocity[1]-2700)/8+2700;f.velocity[2]/=8;
        for(auto& rate:raw_rates)rate/=8;
    } else if(steering::next_random(seed)%1000>800)f.spin.gravity=false;
    if(profile.space)f.spin.gravity=false;
    for(int j=0;j<3;++j)f.spin.rates[j]=raw_rates[j]/1024;
    return true;
}
inline void advance_fragment(Fragment& f,const SteeringTables& t,int now,bool visible) {
    const int elapsed=now-f.last_motion;
    steering::advance_position(f.position,f.fraction,f.velocity,elapsed);f.last_motion=now;
    if(f.scenery_fall_at>=0) {
        if(now>f.scenery_fall_at)f.velocity[1]=std::max(-5000,f.velocity[1]-(3*elapsed>>2));
        return;
    }
    steering::step_crash(t,f.spin,now,visible,f.velocity,f.basis);
}
// MAING 8006cb94. Each noncentral tagged group slides away from the
// placement, then falls. The three descriptor rates are all in [-2,2]
// and truncate to zero in the effect constructor's division by 1024.
inline void launch_scenery_groups(std::vector<Fragment>& out,const WorldData& world,
    const SteeringTables& tables,int model,steering::Vector origin,int yaw,int now,int occupied) {
    const auto found=world.fragments.find(model);
    if(found==world.fragments.end())return;
    const auto basis=steering::heading_matrix(tables,yaw);
    int lifetime=1000;
    for(const auto& [key,geometry]:found->second) {
        if(key<65536)continue;
        if(occupied>=35)break;
        const auto delta=fragment_point(geometry.centre,basis,{});
        const int length=fragment_length(tables,delta);
        if(!length)continue;
        Fragment f;f.model=model;f.key=key;f.group=geometry.group;f.basis=basis;
        f.position=fragment_point(geometry.centre,basis,origin);
        for(int axis:{0,2})f.velocity[axis]=int(std::int64_t(delta[axis])*1000/length);
        f.last_motion=now;f.deadline=now+lifetime;
        f.scenery_fall_at=now+(lifetime==1000?0:lifetime/2);
        out.push_back(f);++occupied;lifetime+=1200;
    }
}
inline void launch_fragment_model(std::vector<Fragment>& out,const WorldData& world,const SteeringTables& t,
    int model,steering::Vector origin,const steering::Matrix& basis,steering::Vector blast,
    steering::Vector inherited,int now,unsigned& seed,int group=0,int budgeted=0,FragmentLaunchProfile profile={}) {
    const auto found=world.fragments.find(model);if(found==world.fragments.end())return;
    for(const auto& [key,geometry]:found->second) {
        if(group ? key>=65536 || geometry.group!=group : key<65536)continue;
        Fragment f;
        // The original constructor consumes launch randomness before admission.
        if(launch_fragment(f,t,model,key,geometry,origin,basis,blast,inherited,now,seed,key>=65536 || budgeted<35,profile)) {
            out.push_back(f);if(!f.primary)++budgeted;
        }
    }
}
// MAING800876bc walks each authored drawable binding, using its complete HRC
// world transform. Dynamic glow bindings have no authored fragment groups.
inline void launch_fragment_hierarchy(std::vector<Fragment>& out,const WorldData& world,const SteeringTables& t,
    int model,int tree,int hierarchy,steering::Vector origin,const steering::Matrix& basis,
    steering::Vector inherited,int now,unsigned& seed,FragmentLaunchProfile profile={}) {
    const auto bindings=world.shape_trees.find(tree);
    const auto nodes=world.hierarchies.find(hierarchy);
    if(bindings==world.shape_trees.end() || nodes==world.hierarchies.end()) {
        launch_fragment_model(out,world,t,model,origin,basis,origin,inherited,now,seed,0,0,profile);return;
    }
    const auto poses=hierarchy_pose(nodes->second);
    for(const auto& binding:bindings->second) {
        if(binding.transform || !binding.shape)continue;
        const auto found=poses.find(binding.node);
        if(found==poses.end())continue;
        const auto& local=found->second;
        steering::Matrix world_basis{};
        for(int row=0;row<3;++row)for(int col=0;col<3;++col) {
            std::int64_t sum=0;
            for(int k=0;k<3;++k)sum+=std::int64_t(local.basis[row*3+k])*basis[k*3+col];
            world_basis[row*3+col]=std::int16_t(sum>>14);
        }
        launch_fragment_model(out,world,t,binding.shape,fragment_point(local.position,basis,origin),
            world_basis,origin,inherited,now,seed,0,0,profile);
    }
}

}
