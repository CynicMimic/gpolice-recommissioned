// Compare scene random state with retail-fighter-effects.py. Use programs
// exported by retail-fighter-removal.py and a private urban steering import.
#include "mission_files.hpp"
#include "world.hpp"

#include <array>
#include <filesystem>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>

namespace woj::mission {
struct ScenarioProbe {
    static void init(Scenario& s,const SteeringTables& tables,const FlightWorld& world,int id,int due) {
        // HUD contacts take place after the opening camera.
        s.setSteeringTables(tables);
        s.entry=Scenario::Entry::cockpit;
        s.returnPlayerView();
        for(auto& t:s.triggers)t.armed=false;
        auto& a=s.actors.at(id);
        if(!a.active)s.action({5,{id}});
        s.prepare_aircraft(a,world);
        a.arn_collision=false;
        if(!a.active || (a.actor_class!=1 && a.actor_class!=3))
            throw std::runtime_error("Unexpected pilot");
        a.steering.next_callback=due;
        a.steering.last_clock=due-250;
    }
    static std::array<unsigned,3> losses(const MissionFiles& files,const SteeringTables& tables,
                      const FlightWorld& world,int id,int health,int due,bool visible) {
        std::array<unsigned,3> states{};
        for(int i=0;i<2;++i) {
            Scenario s(files.script,files.objectives,files.profiles,&world);
            init(s,tables,world,id,due);
            auto& a=s.actors.at(id);
            if(health>a.max_hull)throw std::runtime_error("Wrong pilot health");
            a.hull=health;
            a.steering.visible=visible;
            s.steering_random_=0;
            if(!i) {
                s.damage(id,health+401);
                states[0]=s.steering_random_;
                s.steering_random_=0;
                s.damage(id,100);
                states[1]=s.steering_random_;
            } else {
                s.damage(id,health);
                s.steering_random_=0;
                s.steer_aircraft(a,world,due,true);
                if(a.active)throw std::runtime_error("Expected breakup on first decision");
                states[2]=s.steering_random_;
            }
        }
        return states;
    }
    static unsigned turn(const MissionFiles& files,const SteeringTables& tables,const FlightWorld& world,
                         int mode,bool visible,unsigned seed) {
        Scenario s(files.script,files.objectives,files.profiles,&world);
        init(s,tables,world,5,37200);
        auto& a=s.actors.at(5);
        a.hull=-1;a.lethal_stage=3;
        auto& c=a.steering;
        c.visible=visible;c.state=27;c.last_clock=37200;
        c.crash.active=true;c.crash.smoke_mode=mode;
        c.crash.previous_field=c.crash.last_spin=37150;
        s.clock=37200./1040;
        s.steering_random_=seed;
        // The shared city queue now owns state 27. Hold all independent
        // callbacks and collision contacts outside this controlled turn.
        for(auto& other:s.actors)if(other.id!=a.id)other.active=false;
        s.fields_=std::uint64_t(37200)*50/1040;
        s.steer_all_ground_turrets(world,37200);
        if(!a.active || c.next_callback!=37200+(visible?50:250))
            throw std::runtime_error("Unexpected pilot deadline");
        return s.steering_random_;
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=3)throw std::runtime_error("Expected program directory and urban import");
    const auto tables=load_steering_tables(std::filesystem::path(argv[2])/"steering.bin");
    FlightWorld world;
    CollisionData collision;
    world.math_tables=&tables;
    world.retail=&collision;
    int losses=0,turns=0;
    std::set<std::tuple<std::string,int>> seen;
    for(int index=0;index<61;++index) {
        std::string name;
        int target=0,health=0,clock=0;
        std::array<unsigned,3> hidden{};
        for(int draw=0;draw<2;++draw) {
            std::string key;
            int id,hp,due,visible;
            std::array<int,3> counts{};
            if(!(std::cin>>key>>id>>hp>>due>>visible>>counts[0]>>counts[1]>>counts[2]) ||
               key.size()!=8 || (key.substr(0,6)!="story-" && key.substr(0,6)!="bonus-") ||
               key.find_first_not_of("0123456789",6)!=std::string::npos || id<0 || hp<=0 ||
               hp>=32200 || due<1000 || due>1000000 || visible!=draw)
                throw std::runtime_error("Invalid PAL loss");
            if(!draw) {
                if(!seen.emplace(key,id).second)throw std::runtime_error("Repeated pilot");
                name=key;target=id;health=hp;clock=due;
            } else if(key!=name || id!=target || hp!=health || due!=clock)
                throw std::runtime_error("Missing visibility pair");
            const auto states=ScenarioProbe::losses(load_mission_files(std::filesystem::path(argv[1])/key),
                                                   tables,world,id,hp,due,draw!=0);
            // Compare only the extra draws caused by visibility. Suppress
            // script subscribers and isolate each repeated hit from the last.
            if(!draw)hidden=states;
            for(unsigned i=0;i<3;++i) {
                if(counts[i]!=50*draw)throw std::runtime_error("Unexpected helper count");
                auto state=hidden[i];
                for(int j=0;j<counts[i];++j)steering::next_random(state);
                if(state!=states[i]) {
                    ++losses;
                    std::cout<<key<<" "<<id<<" "<<i<<" "<<state<<" "<<states[i]<<"\n";
                }
            }
        }
    }
    const auto files=load_mission_files(std::filesystem::path(argv[1])/"story-09");
    for(int mode:{0,1})for(int visible:{0,1})for(unsigned i=0;i<128;++i) {
        unsigned seed,after;
        int kind,shown,count;
        if(!(std::cin>>kind>>shown>>seed>>count>>after) || kind!=mode || shown!=visible ||
           seed!=i || count<0 || count>10)throw std::runtime_error("Invalid PAL turn");
        auto check=seed;
        for(int j=0;j<count;++j)steering::next_random(check);
        if(check!=after)throw std::runtime_error("Inconsistent PAL state");
        if(ScenarioProbe::turn(files,tables,world,mode,visible!=0,seed)!=after)++turns;
    }
    if(!(std::cin>>std::ws).eof())throw std::runtime_error("Extra PAL rows");
    std::cout<<"183 visibility pairs, "<<losses<<" differences. 512 falling turns, "<<turns<<" differences\n";
    return losses || turns?1:0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 2;
}
