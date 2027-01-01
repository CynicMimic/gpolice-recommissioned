#pragma once

#include "../../../shared/stick_force.h"
#include "flight.hpp"
#include <cmath>

namespace woj::controls {

// Short, host-only pulses. No mission clocks, random draws or force state
// enter the simulation. A motor-only device keeps the original pulse values.
struct FlightPulse {
    StickForce force{};
    unsigned motors=0;
};

inline FlightPulse weapon_pulse(mission::PlayerVehicle vehicle,mission::WeaponEffect effect,bool secondary) {
    using mission::PlayerVehicle;
    using mission::WeaponEffect;
    FlightPulse pulse;
    auto& f=pulse.force;
    f.gain=10000;
    f.duration=secondary?100000:45000;
    pulse.motors=secondary?30000:14000;
    switch(effect) {
    case WeaponEffect::bullet:
        f.wave=STICK_SAW_DOWN;
        f.magnitude=vehicle==PlayerVehicle::rhino?5500:3500;
        f.period=vehicle==PlayerVehicle::corsair?14000:22000;
        break;
    case WeaponEffect::laser: case WeaponEffect::epp:
        f.wave=STICK_SINE;
        f.magnitude=4000;
        f.period=effect==WeaponEffect::laser?12000:32000;
        break;
    case WeaponEffect::missile: case WeaponEffect::bomb:
        f.wave=STICK_CONSTANT;
        f.magnitude=effect==WeaponEffect::missile?6500:4500;
        break;
    case WeaponEffect::wingman: case WeaponEffect::ground_team:
        return {};
    }
    f.fade=f.duration/2;
    return pulse;
}

// Project the incoming source into the craft's right/nose plane. Linux
// polar zero pulls back, 9000 pulls left, away from a source on the right.
inline FlightPulse impact_pulse(const mission::Flight& flight,mission::Vec3 source_delta) {
    FlightPulse pulse;
    pulse.motors=50000;
    auto& f=pulse.force;
    f.gain=10000;
    f.duration=150000;
    f.fade=120000;
    f.magnitude=8500;
    const double sy=std::sin(flight.yaw),cy=std::cos(flight.yaw);
    const double sp=std::sin(flight.pitch),cp=std::cos(flight.pitch);
    const double along=source_delta.x*sy+source_delta.z*cy;
    const double up=source_delta.y*cp-along*sp;
    const double right=(source_delta.x*cy-source_delta.z*sy)*std::cos(flight.roll)-up*std::sin(flight.roll);
    const double nose=along*cp+source_delta.y*sp;
    if(std::hypot(right,nose)>0.001) {
        f.wave=STICK_CONSTANT;
        f.direction=int(std::lround(std::atan2(right,nose)*18000/3.14159265358979323846));
    } else {
        f.wave=STICK_SQUARE;
        f.period=50000;
    }
    return pulse;
}

} // namespace woj::controls
