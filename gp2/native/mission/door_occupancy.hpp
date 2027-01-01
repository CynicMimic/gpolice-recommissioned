#pragma once

#include "flight_geometry.hpp"
#include "scenario.hpp"

namespace woj::mission {
// MAING 800ce928 and 800cef2c. NPC door contacts hold the raw height's
// second bit even if a script closes the gate. The player's door response
// still reads only the open command. Sample the surviving contact pairs at
// field end, so simultaneous occupants cannot release each other's doors.
inline void update_door_occupancy(const CollisionData& city,const Scenario& scene) {
    for(const auto& gate:city.gates) {
        const auto center=gate.trigger_center(),half=gate.trigger_half();
        const auto inside=[&](Vec3 p,Vec3 extent,unsigned tag) {
            if(!tag || (tag&0x80000001u))return false;
            return std::abs(p.x-center[0]) < half[0]+extent.x &&
                   std::abs(p.y-center[1]) < half[1]+extent.y &&
                   std::abs(p.z-center[2]) < half[2]+extent.z &&
                   city.pair_mode(0x40000000u,tag)!=0;
        };
        bool occupied=false;
        for(const auto& actor:scene.actors) {
            if(!actor.active || actor.destroyed || !actor.arn_collision || actor.id==scene.player_id ||
               !actor.model || actor.radius<=0)continue;
            auto p=actor.position;
            p.y+=actor.collision_y_offset();
            if(inside(p,actor.collision_half,actor.collision_class)) {occupied=true;break;}
        }
        if(!occupied)for(const auto& slot:scene.civilians.slots) {
            if(!slot.road.active)continue;
            const auto& profile=scene.civilians.profiles[slot.row];
            if((profile.contact&0x18c630) &&
               inside(flight_math::world_vec(slot.road.position),flight_math::world_vec(profile.half),
                      unsigned(profile.contact))) {occupied=true;break;}
        }
        gate.occupied=occupied;
    }
}
} // namespace woj::mission
