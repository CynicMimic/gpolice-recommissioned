// S19. Controlled orders, contact and a supplied update, mirroring retail-turrets19.py.
#include "mission_files.hpp"
#include "target_acquisition.hpp"
#include "world.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static bool eligible(const Scenario& s, int id) {
        const auto& a=s.actors.at(id);
        const auto& registry=s.targetRegistry();
        const auto count=std::count(registry.begin(),registry.end(),id);
        if(count>1)throw std::runtime_error("duplicate turret registration");
        TargetAcquisition lock;
        std::vector<TargetProjection> projections;
        if(count && a.active && !a.destroyed && a.model && a.radius>0)
            projections.push_back({id,160,128,100000,true,false});
        lock.select(projections,false,false,160,128);
        return lock.current==id;
    }

    static bool test(const MissionFiles& files, const SteeringTables& tables, const FlightWorld& world,
                     int id, int when, bool extra) {
        Scenario s(files.script,files.objectives,files.profiles,&world);
        s.setSteeringTables(tables);
        auto& gun=s.actors.at(id);
        if(gun.actor_class!=5 || !eligible(s,id) || gun.hull!=2000)
            throw std::runtime_error("Expected an active S19 turret");
        s.initialize_ground_turrets(gun,when-100);
        gun.ground_turret[0].next=when+21;
        s.action_clock_=when;
        s.action({7,{id}});
        bool pending=eligible(s,id) && gun.active && !gun.destroyed;
        if(extra) {
            s.action_clock_=when+1;
            s.damage(id,200);
        }
        const int remaining=gun.hull;
        pending=pending && eligible(s,id) && remaining==(extra?1800:2000);
        s.action_clock_.reset();
        if(gun.active)s.steer_ground_turrets(gun,world,when+21);
        const auto& registry=s.targetRegistry();
        const bool gone=!eligible(s,id) && gun.destroyed && !gun.active &&
            std::find(registry.begin(),registry.end(),id)==registry.end();
        s.action({5,{id}});
        const bool fresh=eligible(s,id) && gun.hull==2000 && !gun.destroyed;
        std::cout<<id<<' '<<when<<' '<<extra<<' '<<pending<<' '<<remaining<<' '<<gone<<' '<<fresh<<'\n';
        return pending && gone && fresh;
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)throw std::runtime_error("Expected S19 mission assets");
    const auto path=std::filesystem::path(argv[1]);
    const auto files=load_mission_files(path);
    const auto tables=load_steering_tables(path/"steering.bin");
    FlightWorld world;
    world.math_tables=&tables;
    int ok=0;
    for(bool extra:{false,true})
        for(const auto [id,when]:{std::pair{17,41048},{28,44729},{16,98996},{9,105611}})
            ok+=ScenarioProbe::test(files,tables,world,id,when,extra);
    return ok==8?0:1;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 2;
}
