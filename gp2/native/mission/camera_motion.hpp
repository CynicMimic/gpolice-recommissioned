#pragma once
#include "steering.hpp"
#include <algorithm>
#include <cstdlib>

namespace woj::mission {
struct CameraMotionPlan {
    steering::Vector velocity{};
    int interval=500;
    bool arrived=false,teleport=false;
};
// MAING8006f6f4: speed is an original velocity unit per256 clock ticks,
// not a world-units-per-second value. Actor targets keep being followed.
inline CameraMotionPlan camera_motion_plan(const SteeringTables& tables,steering::Vector delta,
                                           int speed,bool waypoint,steering::Vector drift={}) {
    CameraMotionPlan out;
    if(!speed) {out.velocity=drift;out.teleport=true;return out;}
    if(waypoint && steering::distance(delta)<300) {out.velocity=drift;out.arrived=true;return out;}
    const auto direction=steering::normalized(tables,delta);
    for(int i=0;i<3;++i)out.velocity[i]=int((std::int64_t(direction[i])*speed)>>14);
    int axis=0;
    for(int i=1;i<3;++i) if(std::abs(delta[i])>std::abs(delta[axis]))axis=i;
    const int distance=std::abs(delta[axis]),velocity=std::abs(out.velocity[axis]);
    if(distance<2*velocity)out.interval=int(std::int64_t(distance)*256/std::max(1,velocity));
    if(!out.interval)out.interval=500;
    for(int i=0;i<3;++i)out.velocity[i]+=drift[i];
    return out;
}
struct CameraMotion {
    steering::Vector position{},fraction{},velocity{};
    int last=0,next=0;
    unsigned generation=0;
    bool initialized=false,stopped=false;
    void start(steering::Vector at,int clock,steering::Vector drift={}) {
        *this={};position=at;velocity=drift;last=clock;next=clock+500;initialized=true;stopped=true;
    }
};
inline void advance_camera_motion(const SteeringTables& tables,CameraMotion& state,int now,
                                  unsigned generation,bool moving,steering::Vector target,
                                  int speed,bool waypoint,steering::Vector drift,bool& arrived) {
    // MAING8006f338 integrates the previous velocity before consuming a new
    // command. The constructor's first deadline and subsequent deadlines
    // survive command changes; even stopped cameras keep their callbacks.
    while(state.next<=now) {
        steering::advance_position(state.position,state.fraction,state.velocity,state.next-state.last);
        state.last=state.next;
        if(state.generation!=generation) {state.generation=generation;state.stopped=false;}
        if(!moving || state.stopped) {state.velocity=drift;state.next+=500;continue;}
        steering::Vector offset{};
        for(int i=0;i<3;++i)offset[i]=target[i]-state.position[i];
        const auto plan=camera_motion_plan(tables,offset,speed,waypoint,drift);
        state.velocity=plan.velocity;state.stopped=plan.arrived || plan.teleport;
        if(plan.teleport) {state.position=target;state.fraction={};}
        arrived=plan.arrived;
        state.next+=plan.interval;
    }
}
}
