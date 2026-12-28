// Feed the eight output rows of retail-uplink-chain.py on standard input.
// Use the S04 mission actions and advance only the placed-object clock.
#include "mission_files.hpp"
#include "target_acquisition.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace woj::mission {
using Trace = std::vector<std::array<int,3>>;

struct ScenarioProbe {
    static bool selected(const Scenario& s,int id,bool visible) {
        TargetAcquisition lock;
        std::vector<TargetProjection> projection;
        for(int target:s.targetRegistry()) {
            const auto& a=s.actors.at(target);
            if(a.active && !a.destroyed && a.model && a.radius>0 && target!=s.player_id)
                projection.push_back({target,160,128,100000,target==id && visible,false});
        }
        lock.select(projection,false,false,160,128);
        return lock.current==id && lock.pending<0;
    }

    static bool chain(const MissionFiles& files,int strength,const Trace& events,int observe) {
        Scenario s(files.script,files.objectives,files.profiles);
        s.fired.clear();
        // One observer per fresh run. Capture the first subject in a variable
        // and recover the action clock from an extra, unexpired timer.
        const auto trigger=events.at(observe)[0];
        const int timer=int(s.triggers.size());
        s.triggers.push_back({38,{10000},{}});
        auto& list=s.triggers.at(trigger).actions;
        list.insert(list.begin(),{{47,{0,1}},{0,{timer}}});
        for(std::size_t i=0;i<events.size();) {
            const auto [event,id,due]=events[i];
            const auto& a=s.actors.at(id);
            if(!a.active || a.actor_class!=6 || a.hull!=2000 || !s.triggers[event].armed)
                throw std::runtime_error("Missing armed S04 uplink");
            while(s.source_clock()<unsigned(due-800))++s.fields_;
            if(s.source_clock()!=unsigned(due-800))throw std::runtime_error("Invalid contact field");
            s.clock=s.fields_*.02;
            if(!selected(s,id,true) || selected(s,id,false))return false;
            for(int field=0;field<=38;++field) {
                s.damage(id,strength);
                s.updatePlaced();
                if(!a.active || a.destroyed || a.death_until!=due || !selected(s,id,true) ||
                   selected(s,id,false) || !s.fired.empty())return false;
                ++s.fields_;
                s.clock=s.fields_*.02;
            }
            s.updatePlaced();
            const auto next=std::find_if(events.begin()+i,events.end(),[&](const auto& row){return row[2]!=due;});
            if(s.fired.size()!=std::size_t(next-(events.begin()+i)))return false;
            if(a.active || !a.destroyed || selected(s,id,true) ||
               std::count(s.targetRegistry().begin(),s.targetRegistry().end(),id))return false;
            for(int fired:s.fired) {
                if(i>=events.size() || fired!=events[i][0] || due!=events[i][2])return false;
                if(int(i)==observe)
                    return s.mission_variables[0]==events[i][1] && s.triggers[timer].due==due+10000;
                ++i;
            }
            if(s.fired.empty() || (i<events.size() && events[i][2]==due))return false;
            s.fired.clear();
        }
        return false;
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)throw std::runtime_error("Expected S04 import");
    const auto files=load_mission_files(argv[1]);
    int differences=0;
    for(int strength:{2000,2001}) {
        Trace rows;
        for(auto [due,n]:std::array<std::array<int,2>,4>{{{77780,2},{94379,2},{101867,3},{108564,4}}}) {
            int amount,time;
            if(!(std::cin>>amount>>time) || amount!=strength || time!=due)
                throw std::runtime_error("Invalid PAL contact");
            for(int j=0;j<n;++j) {
                int e,id,when;
                if(!(std::cin>>e>>id>>when) || when!=due || e<16 || e>32 || id< -1 || id>109)
                    throw std::runtime_error("Invalid PAL dispatch");
                rows.push_back({e,id,when});
            }
        }
        for(int i=0;i<int(rows.size());++i) {
            const bool ok=ScenarioProbe::chain(files,strength,rows,i);
            std::cout<<strength<<" "<<rows[i][0]<<" "<<(ok?"match":"different")<<"\n";
            differences+=!ok;
        }
    }
    if(!(std::cin>>std::ws).eof())throw std::runtime_error("Trailing data");
    return differences?1:0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 2;
}
