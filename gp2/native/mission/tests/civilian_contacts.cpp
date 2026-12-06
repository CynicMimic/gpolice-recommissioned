#include "session.hpp"
#include "flight_geometry.hpp"
#include <iostream>
#include <stdexcept>

using namespace woj::mission;
using namespace woj::mission::flight_math;

namespace {
void expect(bool result,const char* what) {
    if(!result)throw std::runtime_error(what);
}

void check_profiles(const std::filesystem::path& assets) {
    const auto tables=load_steering_tables(assets/"steering.bin");
    auto collision=load_collision(assets/"collision.bin");
    FlightWorld world;
    world.math_tables=&tables;
    world.retail=&collision;
    FlightTarget car;
    car.id=AmbientTraffic::first_id;
    car.position={6832128,70000,2506752};
    car.half={500,500,500};car.radius=500;
    car.velocity={0,0,-16000};
    for(unsigned tag:{0x10,0x20,0x200,0x400,0x4000,0x8000,0x80000,0x100000}) {
        car.collision_class=tag;
        for(bool ambient:{false,true})for(bool enabled:{false,true}) {
            car.ambient_civilian=ambient;
            world.targets={car};world.civilian_ship_collisions=enabled;
            Flight f;
            f.spawn(sub(car.position,{100,0,1600}),0);
            f.velocity={0,0,18000};
            f.step(.02,{},world);
            expect(f.civilian_contacts.size()==unsigned(ambient && enabled),"player-only pair admission");
            if(ambient && enabled) {
                const auto& hit=f.civilian_contacts.front();
                expect(hit.offset>0 && hit.offset<=20 && f.contact_damage==0,"timed first contact");
                expect(f.velocity.x<0 && hit.velocity[0]>0,"both bodies deflect");
            }
        }
    }
    car.ambient_civilian=true;
    world.targets={car};
    for(int model:{782,3038}) {
        world.player_model=model;
        Flight f;f.spawn(sub(car.position,{0,0,model==782?1100.:90000.}),0);
        f.set_vehicle(model);f.velocity={0,0,18000};f.step(.02,{},world);
        expect(f.civilian_contacts.empty(),"special profile and distant targets retain original behavior");
    }
}

void check_session(const WorldData& world,const std::filesystem::path& assets,MissionAudio& audio,
                   bool enabled,bool flying,bool repeated) {
    Session s(world,assets,audio,false);
    const auto legacy=s.simulation_identity();
    s.set_civilian_collisions(true);
    const auto enhanced=s.simulation_identity();
    expect(legacy!=enhanced && s.compatible_demo(legacy) && s.compatible_demo(enhanced),"demo compatibility");
    s.select_demo_entry(legacy);expect(s.simulation_identity()==legacy,"legacy replay restores PAL pairs");
    s.select_demo_entry(enhanced);expect(s.simulation_identity()==enhanced,"live contact preference restored");
    s.set_civilian_collisions(enabled);
    auto& traffic=s.scenario.civilians;
    for(auto& slot:traffic.slots)slot.wake=100000;
    auto& slot=traffic.slots.front();
    slot.flying=flying;slot.row=flying?10:0;slot.hull=repeated?40:100;
    const auto& profile=traffic.profiles[slot.row];
    slot.model=profile.model;
    slot.road.active=true;slot.road.flying=flying;
    slot.road.position={6832128,70000,2506752};
    slot.road.velocity={0,0,-4000};slot.road.endpoint=slot.road.position;
    traffic.population[int(flying)]=1;
    const auto start=slot.road.position,approach=slot.road.velocity;
    const int gap=repeated?-1:117;
    const double z=start[2]-player_collider(s.scenario.actors[s.scenario.player_id].model).actor_half-profile.half[2]-gap;
    if(!repeated)traffic.slots.back().wake=1; // Another road callback precedes the swept impact.
    s.flight.position={6832028,70000,z};s.flight.yaw=0;s.flight.velocity={0,0,18000};
    if(repeated)s.flight.last_contact_clock=slot.last_player_contact=s.flight.collision_clock;
    const int player=s.scenario.player_id,health=s.scenario.actors[player].hull;
    s.field(0);
    expect(s.flight.civilian_contacts.size()==unsigned(enabled),"live slot enters player contact list");
    expect(health-s.scenario.actors[player].hull==(enabled && repeated?100:0),"player hull first/repeat");
    if(enabled && repeated) {
        expect(!slot.road.active && !traffic.population[int(flying)] && s.scenario.civilian_kills==1,
               "lethal repeat retires and credits civilian once");
    } else {
        expect(slot.road.active && slot.hull==(repeated?40:100),"first touch preserves civilian health");
        expect((slot.road.velocity[0]>0)==enabled,"live traffic receives deflection only when enabled");
        if(enabled) {
            const auto& hit=s.flight.civilian_contacts.front();
            expect(hit.offset>1,"impact follows the earlier road callback");
            auto position=start;
            steering::Vector fraction{};
            steering::advance_position(position,fraction,approach,hit.offset);
            steering::advance_position(position,fraction,hit.velocity,slot.road.previous_clock-hit.offset);
            expect(slot.road.position==position && slot.road.fraction==fraction,"road changes velocity at the swept time");
        }
    }
}
}

int main(int argc,char** argv) try {
    if(argc!=2)return 2;
    const std::filesystem::path assets=argv[1];
    if(SDL_Init(SDL_INIT_AUDIO))throw std::runtime_error(SDL_GetError());
    check_profiles(assets);
    const auto world=load_world(assets/"world.bin");
    MissionAudio audio(assets/"audio");
    for(bool enabled:{false,true})for(bool flying:{false,true})for(bool repeated:{false,true})
        check_session(world,assets,audio,enabled,flying,repeated);
    std::cout<<"Eight traffic classes, timed two-body deflection, range, special profile, ground/air hulls and kill accounting passed\n";
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
