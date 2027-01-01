#pragma once

#include "flight_feedback.hpp"
#include "scenario.hpp"

namespace woj::controls {

// Snapshot before the simulation advances. The output reads completed
// discharges, never trigger input or an unfulfilled firing request.
struct FlightEvents {
    int player,hull,primary,secondary;
    mission::Vec3 velocity;

    FlightEvents(const mission::Scenario& scene,const mission::Flight& flight):
        player(scene.player_id),hull(player>=0?scene.actors.at(player).hull:0),
        primary(flight.primary_shots),secondary(flight.secondary_shots),velocity(flight.velocity) {}

    FlightPulse after(const mission::Scenario& scene,const mission::Flight& flight) const {
        using mission::WeaponEffect;
        if(player<0 || player!=scene.player_id || scene.cinematic)return {};
        if(scene.actors.at(player).hull<hull) {
            mission::Vec3 source{};
            const int attacker=scene.last_player_attacker;
            if(flight.contact_damage>0) {
                // Approximate the contact direction by velocity lost this field.
                const auto& v=flight.velocity;
                source={velocity.x-v.x,velocity.y-v.y,velocity.z-v.z};
            } else if(attacker>=0 && attacker!=player && std::size_t(attacker)<scene.actors.size()) {
                const auto& p=scene.actors[attacker].position;
                const auto& f=flight.position;
                source={p.x-f.x,p.y-f.y,p.z-f.z};
            }
            return impact_pulse(flight,source);
        }
        const bool alternate=flight.secondary_shots>secondary;
        if(!alternate && flight.primary_shots<=primary)return {};
        WeaponEffect effect=alternate?WeaponEffect::missile:WeaponEffect::bullet;
        for(const auto& request:flight.armament.requests)
            if(request.primary!=alternate && request.effect!=WeaponEffect::wingman &&
               request.effect!=WeaponEffect::ground_team)effect=request.effect;
        return weapon_pulse(flight.inventory.vehicle,effect,alternate);
    }
};

} // namespace woj::controls
