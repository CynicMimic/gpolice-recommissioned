#include "scenario.hpp"
#include <iostream>

namespace woj::mission {
struct ScenarioProbe {
    static bool shot(int type,bool guided,bool visible,bool can_dodge,unsigned seed) {
        Scenario s;
        s.fields_=1;
        s.cinematic=true;
        s.actors.resize(2);
        s.actors[0].id=0;
        s.actors[0].actor_class=4;
        auto& victim=s.actors[1];
        victim.id=1;
        victim.active=victim.arn_collision=true;
        victim.actor_class=1;
        victim.steering.initial.family=1;
        victim.steering.departure=can_dodge?3:0;
        victim.hull=victim.max_hull=2500;
        victim.evasion={50,2500};
        victim.position={0,0,1100};
        victim.radius=70;
        Scenario::Round launch{{},{0,0,104000},1,0};
        launch.weapon=FlightWeapon::missile;
        launch.type=type;
        launch.collision_class=1;
        launch.actor_half=30;
        launch.paired_target=1;
        launch.damage=900;
        launch.guide_period=guided?100:0;
        launch.launch_clock=0;
        s.rounds_.push_back(launch);
        s.steering_random_=seed;
        FlightWorld world;
        world.effect_visible=[visible](Vec3,int,int){return visible;};
        s.advance_rounds(&world);
        if(s.impacts().size()!=1 || !s.rounds().empty() || victim.hull!=1600)return false;
        const auto& hit=s.impacts().front();
        if(hit.actor_id!=1 || hit.expired || hit.age_clock!=10 || hit.presentation_visible!=visible)return false;
        // 80097658 precedes the actor damage callback. In that callback
        // a fighter over its loss threshold can draw again for evasion.
        const int ring=guided && visible?steering::next_random(seed):-1;
        steering::DamageEvasion expected{50,2500};
        expected.start(1600,victim.steering.departure,victim.order_generation,s.source_clock(),seed);
        return hit.contact_roll==ring && s.steering_random_==seed &&
               victim.evasion.mode==expected.mode && victim.evasion.end==expected.end;
    }
};
}

int main() {
    unsigned tests=0,bad=0;
    for(int type:{1,11})for(bool guided:{false,true})for(bool visible:{false,true})
    for(bool dodge:{false,true})for(unsigned i=0;i<32;++i) {
        ++tests;
        if(!woj::mission::ScenarioProbe::shot(type,guided,visible,dodge,0x9e3779b9U*i))++bad;
    }
    std::cout<<tests<<" contacts, "<<bad<<" ring or damage mismatches\n";
    return bad?1:0;
}
