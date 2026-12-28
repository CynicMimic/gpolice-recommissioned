#pragma once

#include "steering.hpp"

namespace woj::mission {

struct RoadProbe {
    // MAING/GAME.BIN results for the front suspension, body and rear suspension.
    int distance=0;
    bool hit=false;
    steering::Vector normal{};
};

struct RhinoMotion {
    using Vector=steering::Vector;
    using Matrix=steering::Matrix;
    Vector velocity{};
    int clock=0,previous_pad=0,mode=9,throttle=0,steer=0;
    int forward_release=-1000,reverse_release=-1000;
    int boost_press=0,boost_end=0,boost_count=0;
    bool boost=false,started=false;
    int forward=0,previous_forward=0,side=0,previous_side=0,up=0,previous_up=0;
    int weight=0,front_grip=0,rear_grip=0,turn_rate=0,wheel=0,brake=0;
    int heading=0,ground=1,clearance=0,surface_roll=0,surface_pitch=0;
    int body_pitch=0,body_roll=0,air_pitch=0,air_roll=0,force=0, wheel_spin=0;
    // Sound only. Preserve the brake onset across fields without consuming
    // random draws from the driving, collision or mission controllers.
    int skid_state=0,skid_fields=0,skid_pitch=0;
    unsigned skid_seed=1;
    int crash_volume=0;
    bool crash_skid=false;

    Matrix body(const SteeringTables&) const;
    void update(const SteeringTables&,unsigned pad,int elapsed,const std::array<RoadProbe,3>& ground_samples);
};
}
