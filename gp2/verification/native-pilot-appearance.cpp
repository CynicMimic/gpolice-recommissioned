// Construct the first dormant pilot in each class from a supplied PAL HUD.
// The anchor controls change the placement while retaining its live body.
#include "mission_files.hpp"
#include "world.hpp"

#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>

namespace woj::mission {
struct ScenarioProbe {
    int order=0,own=0,anchor=0,flip=0,point=0,restore=0;
    int failures() const {return order+own+anchor+flip+point+restore;}

    void test(const MissionFiles& files,const FlightWorld& world,int id,int kind,const std::string& mode,
              bool after,int delivered,int reply,bool pending,int source,int origin,int state,int saved) {
        Scenario s(files.script,files.objectives,files.profiles,&world);
        for(auto& t:s.triggers)t.armed=false;
        s.fired.clear();
        auto& a=s.actors.at(id);
        auto& target=s.actors.at(4);
        if(a.actor_class!=kind || !s.pilot_orders(a))
            throw std::runtime_error("Expected an original pilot");
        if(a.active)s.action({6,{id}});
        if(!target.active)s.action({5,{4}});
        auto& placement=s.objects.at(4).placement_flags;
        if((a.spawn_flags&1)!=source || (placement&1)!=origin)
            throw std::runtime_error("Unexpected placement flags");
        const int initial=a.spawn_flags;
        int destination=4;
        if(mode=="flip")placement^=1;
        if(mode=="point0" || mode=="point1") {
            destination=int(s.actors.size());
            s.actors.emplace_back();
            s.actors.back().spawn=s.actors[4].spawn;
            s.objects.push_back({-2,mode=="point0"?65536:1,-1,-1,false,{destination}});
        }
        s.action_clock_=93000;
        if(!after)s.action({2,{id,4}});
        if(mode=="own")s.action({5,{id}});
        else s.action({28,{id,destination}});
        if(after)s.action({2,{id,4}});
        // Extending the point table can move the actor vector.
        const auto& fresh=s.actors[id];
        const auto& c=fresh.steering;
        if(!fresh.active || c.activation_clock!=93000)
            throw std::runtime_error("Unexpected pilot activation");
        if(fresh.orders.delivered!=delivered || fresh.orders.acknowledged!=reply ||
           fresh.orders.pending!=pending || fresh.order!=(pending?2:0) || fresh.target!=(pending?4:-1))++order;
        if(c.state!=state || c.parked!=bool(state) || c.gate_course || c.gate_return_state!=saved) {
            if(mode=="own")++own;
            else if(mode=="anchor")++anchor;
            else if(mode=="flip")++flip;
            else ++point;
        }
        if(fresh.spawn_flags!=initial)++restore;
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=3)throw std::runtime_error("Expected program directory and B13 import");
    const auto tables=load_steering_tables(std::filesystem::path(argv[2])/"steering.bin");
    FlightWorld world;
    world.math_tables=&tables;
    CollisionData collision;
    world.retail=&collision;
    ScenarioProbe probe;
    std::set<std::tuple<std::string,int,std::string,bool>> seen;
    for(int i=0;i<750;++i) {
        std::string key,mode;
        int id,kind,delivered,reply,source,origin,state,saved;
        bool after,pending;
        if(!(std::cin>>key>>id>>kind>>mode>>after>>delivered>>reply>>pending>>source>>origin>>state>>saved) ||
           key.size()!=8 || (key.substr(0,6)!="story-" && key.substr(0,6)!="bonus-") ||
           key.find_first_not_of("0123456789",6)!=std::string::npos || id<=4 || (kind!=1 && kind!=3) ||
           (mode!="own" && mode!="anchor" && mode!="flip" && mode!="point0" && mode!="point1") ||
           !seen.emplace(key,id,mode,after).second)
            throw std::runtime_error("Invalid PAL appearance row");
        const auto path=std::filesystem::path(argv[1])/key;
        world.space=std::filesystem::exists(path/"orbital-residue.bin");
        const auto files=load_mission_files(path);
        try {
            probe.test(files,world,id,kind,mode,after,delivered,reply,pending,source,origin,state,saved);
        } catch(const std::exception& e) {
            std::cerr<<key<<" "<<id<<" "<<mode<<" "<<after<<" "<<e.what()<<"\n";
            return 2;
        }
    }
    if(!(std::cin>>std::ws).eof())throw std::runtime_error("Extra PAL data");
    std::cout<<seen.size()<<" appearances "<<probe.order<<" order "<<probe.own<<" own "<<probe.anchor
             <<" anchor "<<probe.flip<<" flip "<<probe.point<<" point "<<probe.restore<<" restore\n";
    return probe.failures()?1:0;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<"\n";
    return 2;
}
