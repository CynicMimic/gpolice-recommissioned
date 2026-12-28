// S27. Supply the same proximity entries, contacts and updates as retail-turrets27.py.
#include "mission_files.hpp"
#include "target_acquisition.hpp"
#include "world.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <tuple>

namespace woj::mission {
struct ScenarioProbe {
    static bool eligible(const Scenario& s,int id) {
        const auto& a=s.actors.at(id);
        const auto& registry=s.targetRegistry();
        const auto count=std::count(registry.begin(),registry.end(),id);
        if(count>1)throw std::runtime_error("Duplicate asteroid registration");
        TargetAcquisition lock;
        std::vector<TargetProjection> projected;
        if(count && a.active && !a.destroyed && a.model && a.radius>0)
            projected.push_back({id,256,128,100000,true,false});
        lock.select(projected,true,false,256,128);
        return lock.current==id;
    }

    static bool test(const MissionFiles& files,const SteeringTables& tables,const FlightWorld& world,
                     const std::filesystem::path& contacts,int extra,int last) {
        Scenario s(files.script,files.objectives,files.profiles,&world);
        s.setSteeringTables(tables);
        // Supply removal notifications without simulating the first wave.
        int losses[][2]={{5,40100},{20,56546},{21,70600},{22,92418},{36,103368},
                         {37,123858},{38,135836},{39,142394},{40,154532},{41,161990},{43,277472}};
        for(const auto& [id,t]:losses) {
            auto& a=s.actors.at(id);
            if(!a.active)throw std::runtime_error("Missing first-wave actor");
            s.action_clock_=t;
            a.active=false;
            a.destroyed=true;
            s.removePlaced(a);
            // Supply E25 explicitly on players that defer inactive subscriptions.
            if(id==41 && !s.actors.at(43).active)s.fire(25);
        }
        if(!s.triggers.at(41).armed || !s.triggers.at(28).armed)
            throw std::runtime_error("Expected S27 loss subscriptions");
        for(int id=44;id<=54;++id) {
            auto& a=s.actors.at(id);
            if(!eligible(s,id) || a.hull!=2500 || a.actor_class!=5)
                throw std::runtime_error("Expected live asteroid");
            s.initialize_ground_turrets(a,161990);
        }
        enum Kind {hit,order,wake};
        std::vector<std::tuple<int,Kind,int,int>> jobs;
        std::ifstream source(contacts);
        for(int t,id,amount;source>>t>>id>>amount;) {
            if(id<44 || id>54 || (amount!=200 && amount!=400))
                throw std::runtime_error("Invalid contact");
            jobs.emplace_back(t,hit,id,amount);
        }
        if(!source.eof() || jobs.size()!=68)throw std::runtime_error("Expected 68 asteroid contacts");
        int orders[][4]={{50,35,382500,382950},{46,31,383000,383176},{48,33,383000,383332},
                         {49,34,383000,383051},{53,38,385000,385103},{54,39,387500,last}};
        for(const auto& [id,event,t,due]:orders) {
            jobs.emplace_back(t,order,id,event);
            jobs.emplace_back(due,wake,id,0);
            s.actors.at(id).ground_turret[0].next=due;
        }
        if(extra)jobs.emplace_back(387501,hit,54,extra);
        std::stable_sort(jobs.begin(),jobs.end(),[](const auto& l,const auto& r){
            return std::get<0>(l)<std::get<0>(r);
        });
        int retired=0,pending=0,group=0;
        bool valid=true;
        for(const auto& [t,kind,id,value]:jobs) {
            auto& a=s.actors.at(id);
            s.action_clock_=t;
            auto start=s.fired.size();
            if(kind==hit) {
                s.damage(id,value);
                if(t==387501)valid&=extra<=2300?(eligible(s,id) && a.hull==2300-extra):!eligible(s,id);
            } else if(kind==order) {
                s.event_first=id;s.event_second=72;
                s.fire(value);
                s.event_first=s.event_second=-1;
                pending+=eligible(s,id);
            } else if(a.active)s.steer_ground_turrets(a,world,t);
            if(id==54 && !a.active && !retired)retired=t;
            for(;start<s.fired.size();++start)if(s.fired[start]==41)group=t;
        }
        const auto& events=s.fired;
        const int expected=extra>2300?387501:last;
        valid&=pending==6 && retired==expected && group==expected && events.size()>=2 &&
            events[events.size()-2]==28 && events.back()==41 && s.actors.at(55).active;
        for(int id=44;id<=54;++id)valid&=!eligible(s,id) && !s.actors[id].active;
        std::cout<<extra<<' '<<last<<' '<<pending<<' '<<retired<<' '<<group<<' '<<valid<<'\n';
        return valid;
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=3)return 2;
    const auto path=std::filesystem::path(argv[1]);
    const auto files=load_mission_files(path);
    const auto tables=load_steering_tables(path/"steering.bin");
    FlightWorld world;
    world.math_tables=&tables;
    world.space=true;
    int passed=0;
    for(int extra:{0,200,2300,2400})
        for(int wake:{387521,387822})
            passed+=ScenarioProbe::test(files,tables,world,argv[2],extra,wake);
    return passed==8?0:1;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 2;
}
