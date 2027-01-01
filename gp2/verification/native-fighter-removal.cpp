// Controlled urban fighter receiver. Use retail-fighter-removal.py --programs
// for the mission programs. No camera, flight path or whole-scene schedule.
#include "mission_files.hpp"
#include "world.hpp"

#include <algorithm>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace woj::mission {
struct ScenarioProbe {
    static bool test(const MissionFiles& files,const FlightWorld& world,int id,int hp,
                     int due,int excess,bool replace) {
        Scenario s(files.script,files.objectives,files.profiles,&world);
        for(auto& t:s.triggers)t.armed=false;
        s.fired.clear();
        auto& a=s.actors.at(id);
        s.action_clock_=due-1000;
        if(!a.active)s.action({5,{id}});
        s.action_clock_.reset();
        const auto count=[&] {
            const auto& r=s.targetRegistry();
            return std::count(r.begin(),r.end(),id);
        };
        if(!a.active || a.max_hull<hp || count()!=1)
            throw std::runtime_error("Unexpected initial pilot or registration");
        // The HUD capture can already include incoming fire. Supply the
        // observed health, not the maximum loaded from the profile.
        a.hull=hp;
        // Isolate this loss. Monitor the notification through a timer and
        // exercise replacement on the six rows which reuse the script ID.
        const int trigger=int(s.triggers.size()),timer=trigger+1;
        s.triggers.push_back({10,{id,0},{{0,{timer}}}});
        if(replace)s.triggers.at(trigger).actions.push_back({5,{id}});
        s.triggers.push_back({38,{10000},{}});
        s.activate(trigger);
        if(!s.pilot_orders(a))throw std::runtime_error("Expected original action controller");
        a.arn_collision=false;
        s.prepare_aircraft(a,world);
        a.steering.next_callback=due;a.steering.last_clock=due-250;
        s.fields_=std::uint64_t(due-1)*50/1040;
        s.damage(id,hp+excess);
        if(!a.active || count()!=1 || a.hull!=-excess || !s.fired.empty())return false;
        s.damage(id,100);
        if(!a.active || count()!=1 || a.hull!=-excess-100 || !s.fired.empty() ||
           a.steering.state!=21 || a.steering.next_callback!=due)return false;
        s.steer_aircraft(a,world,due,true);
        if(s.fired!=std::vector<int>{trigger} || !s.triggers[timer].armed ||
           s.triggers[timer].due!=due+10000 || a.active!=replace || count()!=int(replace))return false;
        // A pilot that reuses the script ID must keep its Appear deadline.
        // Never add the old body's 250-clock callback period to the new one.
        const auto& c=a.steering;
        return !replace || (a.hull==hp && !a.destroyed && c.activation_clock==due &&
                            a.position.x==a.spawn.x && a.position.y==a.spawn.y && a.position.z==a.spawn.z && c.next_callback>due && c.next_callback<=due+200 &&
                            (c.next_callback-due)%50==0);
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=3)throw std::runtime_error("Expected program directory and B13 import");
    const auto tables=load_steering_tables(std::filesystem::path(argv[2])/"steering.bin");
    FlightWorld world;
    world.math_tables=&tables;
    // Use original mission order handling. The world remains empty so
    // no terrain or neighbours interfere with these contact cases.
    CollisionData collision;
    world.retail=&collision;
    int id,health,due,excess,calls,replaced,failed=0;
    std::string key;
    std::set<std::tuple<std::string,int,int>> seen;
    for(int i=0;i<122;++i) {
        if(!(std::cin>>key>>id>>health>>due>>excess>>calls>>replaced) ||
           key.size()!=8 || (key.substr(0,6)!="story-" && key.substr(0,6)!="bonus-") ||
           key.find_first_not_of("0123456789",6)!=std::string::npos ||
           id<0 || health<=0 || health>=32200 || due<1000 || due>1000000 ||
           (excess!=400 && excess!=401) || calls!=excess-399 || (replaced!=0 && replaced!=1) ||
           !seen.emplace(key,id,excess).second)
            throw std::runtime_error("Invalid PAL row");
        const auto files=load_mission_files(std::filesystem::path(argv[1])/key);
        try {
            if(!ScenarioProbe::test(files,world,id,health,due,excess,replaced)) {
                std::cout<<"different "<<key<<" "<<id<<" "<<excess<<"\n";
                ++failed;
            }
        } catch(const std::exception& e) {
            std::cerr<<key<<" "<<id<<": "<<e.what()<<"\n";
            return 2;
        }
    }
    if(!(std::cin>>std::ws).eof())throw std::runtime_error("Extra PAL data");
    std::cout<<"122 fighter contacts, "<<failed<<" differences\n";
    return failed?1:0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 2;
}
