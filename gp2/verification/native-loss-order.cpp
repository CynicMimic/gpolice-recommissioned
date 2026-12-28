// Compare immediate reinforcement and loss ordering against retail-loss-order.py.
#include "mission_files.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace woj::mission {
using Trace = std::vector<std::array<int,3>>;

struct ScenarioProbe {
    static void isolate(Scenario& s) {
        for(auto& event:s.triggers)event.armed=false;
        s.fired.clear();
    }

    static bool reinforce(const MissionFiles& files,int mask,const Trace& trace) {
        Scenario s(files.script,files.objectives,files.profiles,nullptr,false,nullptr,1,true);
        isolate(s);
        auto& t=s.triggers.at(64);
        const auto group=s.members(113);
        if(t.test!=19 || t.args.at(0)!=113 || group!=std::vector<int>{50,51,53,54,70,69})
            throw std::runtime_error("Expected S13 E64");
        for(int i=0;i<6;++i)s.actors.at(group[i]).active=!(mask&(1<<i));
        s.action_clock_=761259;
        s.activate(64);
        if(!t.armed || s.fired.size()!=trace.size())return false;
        std::uint64_t prev=0;
        for(std::size_t i=0;i<trace.size();++i) {
            const auto [event,id,when]=trace[i];
            const auto& a=s.actors.at(id);
            if(s.fired[i]!=event || !a.active || a.target!=4 || a.order!=2 ||
               a.steering.activation_clock!=when || a.steering.schedule_order<=prev)return false;
            prev=a.steering.schedule_order;
        }
        return std::all_of(group.begin(),group.end(),[&](int id){return s.actors[id].active;});
    }

    static bool siblings(const MissionFiles& files,int test,const Trace& trace) {
        Scenario s(files.script,files.objectives,files.profiles);
        isolate(s);
        auto& a=s.actors.at(109);
        if(!a.active || a.hull!=2000 || a.actor_class!=6)
            throw std::runtime_error("Expected S04 first uplink");
        const int change=test%3-1;
        for(int i=0;i<3;++i) {
            // Capture the subject through a script variable and the action clock
            // through a timer. The timer will not expire during this test.
            auto& e=s.triggers.at(16+i);
            e={((i+test/3)%2)?10u:19u,{109,0},{{47,{0,1}},{0,{20+i}}}};
            e.armed=!(i==2 && change==0);
            if(!i && change>=0)e.actions.push_back({unsigned(change),{18}});
            s.triggers.at(20+i)={38,{10000},{}};
        }
        s.fields_=3701;
        while(s.source_clock()<76980)++s.fields_;
        if(s.source_clock()!=76980)throw std::runtime_error("Unexpected field conversion");
        s.clock=s.fields_*.02;
        s.damage(109,2000);
        const auto& targets=s.target_registry_;
        auto present=[&]{return std::find(targets.begin(),targets.end(),109)!=targets.end();};
        if(!s.fired.empty() || !a.active || a.destroyed || a.death_until!=77780 || !present())return false;
        for(int i=0;i<38;++i) {
            s.damage(109,2000);
            s.tick(.02,s.actors[s.player_id].position);
            if(!s.fired.empty() || !a.active || a.destroyed || a.death_until!=77780 || !present())return false;
        }
        s.tick(.02,s.actors[s.player_id].position);
        s.tick(.02,s.actors[s.player_id].position);
        if(a.active || !a.destroyed || a.death_until || present() || s.fired.size()!=trace.size())return false;
        for(std::size_t i=0;i<trace.size();++i) {
            const auto [event,id,when]=trace[i];
            if(s.fired[i]!=event || s.mission_variables[0]!=id ||
               s.triggers.at(event+4).due!=when+10000)return false;
        }
        return true;
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=3)throw std::runtime_error("Expected S13 and S04 import folders");
    const auto troops=load_mission_files(argv[1]),uplink=load_mission_files(argv[2]);
    int failed=0;
    for(int row=0;row<70;++row) {
        int mission,test,n;
        const bool group=row<64;
        if(!(std::cin>>mission>>test>>n) || mission!=(group?13:4) || test!=(group?row:row-64)
           || n!=(group?__builtin_popcount(unsigned(row)):(test%3==2?2:3)))
            throw std::runtime_error("Missing or unordered PAL case");
        Trace trace(n);
        for(auto& entry:trace) {
            auto& [event,id,when]=entry;
            if(!(std::cin>>event>>id>>when) || (group?(event!=64 || id<0 || id>70 || when!=761259):
                (event<16 || event>18 || id!=109 || when!=77780)))
                throw std::runtime_error("Invalid PAL event");
        }
        bool ok=group?ScenarioProbe::reinforce(troops,test,trace):ScenarioProbe::siblings(uplink,test,trace);
        std::cout<<mission<<" "<<test<<" "<<(ok?"match":"different")<<"\n";
        failed+=!ok;
    }
    if(!(std::cin>>std::ws).eof())throw std::runtime_error("Extra PAL data");
    std::cout<<failed<<" differences in 70 controlled cases\n";
    return failed?1:0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 2;
}
