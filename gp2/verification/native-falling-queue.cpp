// Isolate the state 27 turn. Movie 1 pilot 38 runs at 15550 and
// waits until 15800 while hidden. Other inputs exercise queue boundaries.
#include "mission_files.hpp"
#include <iostream>

namespace woj::mission {
struct ScenarioProbe {
    enum Case { normal, orbital, custom, player, transport, inactive, no_crash };
    static bool replay(bool movie,bool visible,bool reverse,Case mode) {
        Scenario s;
        SteeringTables tables{};
        FlightWorld world;
        CollisionData collision;
        world.math_tables=&tables;
        world.retail=&collision;
        world.space=mode==orbital;
        s.world_=&world;
        s.steering_tables_=&tables;
        s.cinematic=movie;
        s.custom_required=mode==custom?1:-1;
        s.player_id=mode==player?1:0;
        s.actors.resize(3);
        s.objects.resize(3);
        s.actors[0].active=false;
        const int due=15550,period=visible?50:250;
        s.fields_=std::uint64_t(due-1)*50/1040;
        s.turret_schedule_order_=2;
        for(int id:{1,2}) {
            auto& a=s.actors[id];
            a.id=id;
            a.actor_class=id==1?1:3;
            a.active=mode!=inactive;
            a.order=13;
            a.lethal_stage=3;
            a.hull=-400;
            auto& c=a.steering;
            c.active=true;
            c.initial.family=mode==transport?3:1;
            c.state=mode==transport?26:27;
            c.visible=visible;
            c.crash.active=mode!=no_crash;
            c.next_callback=due;
            c.last_clock=due-30;
            c.schedule_order=reverse?3-id:id;
        }
        if(mode!=normal)s.actors[2].active=false;
        // In gameplay, the two visible pilots each test for smoke.
        // From zero the first two low 13-bit values are 1 and 4154,
        // both below the threshold for another effect.
        unsigned expected=s.randomState()=0;
        if(visible && !movie) {
            steering::next_random(expected);
            steering::next_random(expected);
        }
        auto& a=s.actors[1];
        auto& c=a.steering;
        s.steer_all_ground_turrets(world,due-1);
        if(a.hull!=-400 || c.next_callback!=due || s.turret_schedule_order_!=2)return false;
        s.steer_all_ground_turrets(world,due);
        if(mode!=normal)
            return a.hull==-400 && c.next_callback==due && s.turret_schedule_order_==2;
        if(a.hull!=-1 || c.next_callback!=due+period || c.motion.interval!=period ||
           c.schedule_order!=(reverse?4u:3u) || s.actors[2].steering.schedule_order!=(reverse?3u:4u) ||
           s.randomState()!=expected || c.last_clock!=due-30)return false;
        s.damage(1,399,2);
        s.steer_all_ground_turrets(world,due+period-1);
        if(a.hull!=-400 || c.state!=27 || s.turret_schedule_order_!=4)return false;
        // An impact between turns can now promote this same body to state 21.
        s.damage(1,1,2);
        if(visible && !movie)for(int j=0;j<50;++j)steering::next_random(expected);
        return a.active && a.hull==-401 && c.state==21 && c.next_callback==due+period &&
               s.randomState()==expected;
    }
};
}

int main() {
    using Probe=woj::mission::ScenarioProbe;
    int total=0,bad=0;
    for(bool movie:{false,true})for(bool visible:{false,true})for(bool reverse:{false,true})
        for(auto mode:{Probe::normal,Probe::orbital,Probe::custom,Probe::player,
                       Probe::transport,Probe::inactive,Probe::no_crash}) {
            ++total;
            if(!Probe::replay(movie,visible,reverse,mode))++bad;
        }
    std::cout<<total<<" falling pilot queue cases, "<<bad<<" mismatches\n";
    return bad?1:0;
}
