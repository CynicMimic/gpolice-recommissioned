// Compare pending B13 fighter losses to the controlled retail-raptor-waves.py cases.
#include "mission_files.hpp"
#include "world.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace woj::mission {
struct ScenarioProbe {
    static bool test(const MissionFiles& files,const SteeringTables& tables,const FlightWorld& world,
                     int initial,int extra,int phase,int due,int health) {
        Scenario s(files.script,files.objectives,files.profiles,&world);
        s.setSteeringTables(tables);
        s.action_clock_=10000;
        s.fire(3);
        s.action_clock_.reset();
        s.fired.clear();
        auto& a=s.actors.at(5);
        auto registered=[&] {
            const auto& targets=s.targetRegistry();
            return std::count(targets.begin(),targets.end(),5);
        };
        if(!a.active || a.hull!=1200 || registered()!=1 || !s.triggers.at(4).armed)
            throw std::runtime_error("Missing B13 first group");
        if(!s.pilot_orders(a))throw std::runtime_error("Expected original action controller");
        a.arn_collision=false;
        s.prepare_aircraft(a,world);
        auto& c=a.steering;
        c.next_callback=28500;
        c.last_clock=28250;
        c.visible=false;
        s.fields_=1370;
        const int timer=int(s.triggers.size());
        s.triggers.push_back({38,{10000},{}});
        s.triggers.at(4).actions.push_back({0,{timer}});
        s.damage(5,initial);
        if(phase) {
            s.steering_random_=phase==22?30:31;
            s.steer_aircraft(a,world,28500,true);
            if(phase==27)s.steer_aircraft(a,world,28750,true);
            if(c.state!=phase || a.hull!=-1 || c.next_callback!=due)
                throw std::runtime_error("Unexpected crash phase "+std::to_string(c.state)+" at "+std::to_string(c.next_callback));
        }
        if(extra)s.damage(5,extra);
        if(a.hull!=health || !a.active || a.destroyed || c.state!=21 || c.next_callback!=due ||
           registered()!=1 || !s.fired.empty() || s.actors[6].active)return false;
        s.steer_aircraft(a,world,due,true);
        return !a.active && a.destroyed && !registered() && s.fired==std::vector<int>{4} &&
               s.triggers[timer].armed && s.triggers[timer].due==due+10000 &&
               s.actors[6].active && s.actors[7].active && s.actors[6].steering.activation_clock==due;
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)throw std::runtime_error("Expected B13 import directory");
    const auto path=std::filesystem::path(argv[1]);
    const auto files=load_mission_files(path);
    const auto tables=load_steering_tables(path/"steering.bin");
    FlightWorld world;
    world.math_tables=&tables;
    // Use original mission order handling. The world remains empty so
    // no terrain or neighbours interfere with these contact cases.
    CollisionData collision;
    world.retail=&collision;
    int failed=0;
    for(int shift:{0,14,14100}) {
        std::string key;
        int dt,trigger,one,two,last,count;
        if(!(std::cin>>key>>dt>>trigger>>one>>two>>last>>count) || key!="wave" || dt!=shift ||
           trigger!=14400+dt || one!=14600+dt || two!=14500+dt || last!=18900+dt || count!=23)
            throw std::runtime_error("Unexpected PAL activation trace");
    }
    for(const auto& hits:std::array<std::array<int,2>,4>{{{1601,0},{1600,1},{1601,100},{1200,401}}}) {
        std::string key;
        int initial,extra,health,count,due;
        if(!(std::cin>>key>>initial>>extra>>health>>count>>due) || key!="overkill" ||
           initial!=hits[0] || extra!=hits[1] || health!=1200-initial-extra ||
           count!=(initial==1601 && extra==100?2:1) || due!=28500)
            throw std::runtime_error("Unexpected PAL overkill row");
        if(!ScenarioProbe::test(files,tables,world,initial,extra,0,due,health))++failed;
    }
    for(int state:{22,27}) {
        std::string key;
        int phase,health,due;
        if(!(std::cin>>key>>phase>>health>>due) || key!="fall" || phase!=state || health!=-402 ||
           due!=(phase==22?28750:29000))
            throw std::runtime_error("Unexpected PAL fall row");
        if(!ScenarioProbe::test(files,tables,world,1200,401,phase,due,health))++failed;
    }
    if(!(std::cin>>std::ws).eof())throw std::runtime_error("Extra PAL rows");
    std::cout<<"6 fighter losses, "<<failed<<" differences\n";
    return failed?1:0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 2;
}
