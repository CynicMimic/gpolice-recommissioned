// Compare PAL Story 13 event 64 against retail-inactive-group.py.
#include "session.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static void repeat(Scenario& s,int event,int ref,const std::vector<int>& expected) {
        auto& t=s.triggers.at(event);
        if(t.test!=19 || t.args.at(0)!=ref || t.args.at(1)!=0 || s.members(ref)!=expected)
            throw std::runtime_error("Unexpected reinforcement group");
        for(auto& other:s.triggers)other.armed=false;
        s.fired.clear();
        s.action({5,{ref}},nullptr);
        s.activate(event);
        s.mission_variables[0]=s.player_id;
        for(int id:expected) {
            s.action({6,{id}},nullptr);
            auto& a=s.actors.at(id);
            const auto gen=a.order_generation;
            const auto before=s.fired.size();
            s.tick(.02,{});
            s.tick(.02,{});
            if(!a.active || a.order!=2 || a.target!=s.player_id || a.order_generation!=gen+1 ||
               !t.armed || s.fired.size()!=before+1 || s.fired.back()!=event)
                throw std::runtime_error("Repeat order lost at event "+std::to_string(event));
        }
        std::cout<<"Event "<<event<<" restored and ordered "<<expected.size()<<" members\n";
    }

    static void check(Scenario& s) {
        auto& t=s.triggers.at(64);
        const auto group=s.members(113);
        if(t.test!=19 || t.args.at(0)!=113 || t.args.at(1)!=0 ||
           group!=std::vector<int>{50,51,53,54,70,69})
            throw std::runtime_error("Expected Story 13 event 64");
        for(auto& event:s.triggers)event.armed=false;
        s.fired.clear();
        for(int row=0;row<128;++row) {
            int selector,mask,pass,subject;
            if(!(std::cin>>selector>>mask>>pass>>subject) || selector!=row/64 || mask!=row%64)
                throw std::runtime_error("Missing or unordered PAL query");
            t.args[1]=selector;
            for(int i=0;i<6;++i)s.actors[group[i]].active=!(mask&(1<<i));
            // A previous event may have left unrelated operands behind.
            s.event_first=29;s.event_second=30;
            if(s.matches(t)!=bool(pass) || (pass && (s.resolveActor(0)!=subject || s.event_second!=-1)))
                throw std::runtime_error("Wrong inactive subject at row "+std::to_string(row)+
                                         ", expected "+std::to_string(subject)+", got "+
                                         std::to_string(s.resolveActor(0)));
            s.custom_required=0;
            if(s.matches(t)!=bool(pass))throw std::runtime_error("Custom Any/All changed");
            s.custom_required=-1;
        }
        if(!(std::cin>>std::ws).eof())throw std::runtime_error("Extra input");
        // Use the authored actions, including the self-rearm and counter.
        t.args[1]=0;
        s.action({5,{113}},nullptr);
        s.activate(64);
        for(int n=0;n<10;++n) {
            auto& a=s.actors[group[n%6]];
            auto generation=a.order_generation;
            s.damage(a.id,a.max_hull+1000,s.player_id);
            if(a.active || !a.destroyed)throw std::runtime_error("No fighter loss");
            s.tick(.02,{});
            if(!a.active || a.destroyed || a.hull!=a.max_hull || a.target!=4 ||
               a.order!=2 || a.order_generation!=generation+1 || !t.armed)
                throw std::runtime_error("Missing respawn or attack order");
            s.tick(.02,{});
            if(std::count(s.fired.begin(),s.fired.end(),64)!=n+1 ||
               std::count(s.fired.begin(),s.fired.end(),65)!=(n==9) || s.flag(33)!=(n==9))
                throw std::runtime_error("Unexpected reinforcement count or flag 33");
        }
        std::cout<<"128 PAL subjects, 128 custom predicates and 10 respawns with flag 33 passed\n";
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=3)throw std::runtime_error("Usage: woj-inactive-group-check S13 S28 < vectors");
    const auto files=load_mission_files(argv[1]);
    Scenario game(files.script,files.objectives,files.profiles,nullptr,false,nullptr,1,true);
    ScenarioProbe::check(game);
    Scenario allies(files.script,files.objectives,files.profiles,nullptr,false,nullptr,1,true);
    ScenarioProbe::repeat(allies,12,115,{14,62,63});
    const auto space=load_mission_files(argv[2]);
    Scenario raiders(space.script,space.objectives,space.profiles,nullptr,false,nullptr,1,true);
    ScenarioProbe::repeat(raiders,13,117,{18,17,19,20});
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
