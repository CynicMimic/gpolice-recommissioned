#pragma once
#include "flight.hpp"
#include "model_lighting.hpp"

namespace woj::mission {
struct TransientLight {
    Vec3 position{};
    unsigned start=0;
    int duration=0;
    CraftLight light(unsigned now) const {
        const unsigned age=now-start;
        if(age>=unsigned(duration))return {};
        // 8006e370 / 8006e92c schedule a mode-two radius update every 50 clocks.
        const int step=int(age/50)*50;
        return {65535-step*65535/duration,{255,250,230}};
    }
};

inline TransientLight missile_contact_light(const FlightImpact& hit,bool player,unsigned now) {
    if((hit.weapon!=FlightWeapon::missile && hit.weapon!=FlightWeapon::seeker) || hit.expired ||
        hit.pulse || !hit.presentation_visible || (hit.type==17 && hit.age_clock<200))return {};
    const bool long_flash=player && (hit.type==1 || hit.type==11 || hit.type==13 || hit.type==19);
    return {{hit.position.x+200,hit.position.y+200,hit.position.z+200},now,hit.actor_id>=0 ? 1200 : long_flash ? 2000 : 1300};
}
}
