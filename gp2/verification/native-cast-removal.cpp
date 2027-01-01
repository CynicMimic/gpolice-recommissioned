// Supplied Movie 1 and Movie 3 falling-fighter states, without other aircraft
// or terrain. Check the body deadline and a subscriber to the actual loss.
#include "mission_files.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static bool replay(const MissionFiles& files,const FlightWorld& world,
                       int id,int shooter,int due,int period,bool boundary,bool first_turn) {
        if(!files.cinematic)throw std::runtime_error("Expected a movie import");
        Scenario s(files.script,files.objectives,files.profiles,&world,false,nullptr,1,false,-1,false,true);
        for(auto& t:s.triggers)t.armed=false;
        s.fired.clear();
        s.fields_=std::uint64_t(due-1)*50/1040;
        auto& a=s.actors.at(id);
        s.action_clock_=due-1000;
        if(!a.active)s.action({5,{id}});
        s.action_clock_.reset();
        auto count=[&] {
            const auto& list=s.targetRegistry();
            return std::count(list.begin(),list.end(),id);
        };
        if(!a.active || count()!=1 || aircraft_role(a,s.player_id)!=15 || s.pilot_orders(a))
            throw std::runtime_error("Expected one registered movie fighter with scripted orders");
        const int on_loss=int(s.triggers.size()),timer=on_loss+1;
        s.triggers.push_back({10,{id,0},{{0,{timer}}}});
        s.triggers.push_back({38,{10000},{}});
        s.activate(on_loss);
        a.arn_collision=false;
        s.prepare_aircraft(a,world);
        auto& c=a.steering;
        c.next_callback=due;
        c.last_clock=due-period;
        if(first_turn) {
            c.active=false;
            a.hull=100;
            s.damage(id,501,shooter);
            s.prepare_aircraft(a,world);
        } else {
            a.order=13;
            a.lethal_stage=3;
            a.mission_wreck=true;
            c.crash.active=true;
            c.state=27;
            a.hull=-1;
            s.damage(id,200,shooter);
            if(a.hull!=-201 || c.state!=27 || !a.active || count()!=1)return false;
            s.damage(id,boundary?199:200,shooter);
            if(boundary) {
                if(a.hull!=-400 || c.state!=27 || !a.active || count()!=1)return false;
                s.damage(id,1,shooter);
            }
        }
        if(!a.active || count()!=1 || a.hull!=-401 || c.state!=21 ||
           c.next_callback!=due || !s.fired.empty())return false;
        s.steer_aircraft(a,world,due-1,true);
        if(!a.active || count()!=1 || a.hull!=-401 || c.state!=21 || !s.fired.empty())return false;
        s.steer_aircraft(a,world,due,true);
        return !a.active && a.destroyed && a.hull==-1 && count()==0 &&
               s.fired==std::vector<int>{on_loss} && s.triggers[timer].armed &&
               s.triggers[timer].due==due+10000;
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=3)throw std::runtime_error("Supply Movie 1 and Movie 3 import directories");
    int total=0,bad=0;
    for(int n:{1,2}) {
        const auto tables=load_steering_tables(std::filesystem::path(argv[n])/"steering.bin");
        FlightWorld world;
        world.math_tables=&tables;
        CollisionData collision;
        world.retail=&collision;
        const auto files=load_mission_files(argv[n]);
        for(int mode=0;mode<3;++mode) {
            ++total;
            if(!ScenarioProbe::replay(files,world,n==1?38:71,n==1?18:72,
                                      n==1?15800:66200,n==1?250:50,mode==1,mode==2))++bad;
        }
    }
    std::cout<<total<<" movie fighter cases, "<<bad<<" mismatches\n";
    return bad?1:0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 2;
}
