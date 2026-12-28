// Feed retail-ambush.py output on stdin. Negative IDs indicate Activate calls.
#include "mission_files.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>

namespace woj::mission {
struct ScenarioProbe {
    static bool ambush(const MissionFiles& files,int mask,const std::vector<int>& expected) {
        Scenario s(files.script,files.objectives,files.profiles);
        for(auto& e:s.triggers)e.armed=false;
        s.fired.clear();
        const auto group=s.members(95);
        if(group!=std::vector<int>{14,15,36,37} || s.triggers.at(14).test!=4 ||
           s.triggers.at(15).test!=19 || s.triggers.at(16).test!=0)
            throw std::runtime_error("Expected S05");
        for(int i=0;i<4;++i)s.actors[group[i]].active=mask&(1<<i);
        // Insert an empty Immediate event before each Activate instruction.
        // Its entry in the dispatch history marks the point of subscription.
        const int first=int(s.triggers.size());
        std::vector<int> markers;
        for(int id:{14,15,16}) {
            std::vector<Scenario::Action> actions;
            const auto original=s.triggers.at(id).actions;
            for(const auto& op:original) {
                if(op.code==0) {
                    markers.push_back(-op.args.at(0));
                    actions.push_back({0,{int(s.triggers.size())}});
                    s.triggers.push_back({0,{},{}});
                }
                actions.push_back(op);
            }
            s.triggers.at(id).actions=std::move(actions);
        }
        const int timer=int(s.triggers.size());
        s.triggers.push_back({38,{10000},{}});
        s.triggers[15].actions.push_back({0,{timer}});
        s.event_first=17;
        s.event_second=59;
        s.action_clock_=66000;
        s.triggers[14].armed=true;
        s.fire(14);
        std::vector<int> actual;
        for(int id:s.fired)actual.push_back(id<first?id:markers.at(id-first));
        return actual==expected && s.triggers[10].armed && s.triggers[15].armed==bool(mask) &&
               (mask?!s.triggers[timer].armed:s.triggers[timer].armed && s.triggers[timer].due==76000);
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)throw std::runtime_error("Expected S05 import directory");
    const auto files=load_mission_files(argv[1]);
    int failed=0;
    for(int mask=0;mask<16;++mask) {
        int index,n;
        if(!(std::cin>>index>>n) || index!=mask || n!=(mask?3:8))
            throw std::runtime_error("Invalid S05 reference row");
        std::vector<int> expected(n);
        for(int& id:expected) {
            int clock;
            if(!(std::cin>>id>>clock) || clock!=66000 || !id || id< -18 || id>16)
                throw std::runtime_error("Invalid PAL event");
        }
        if(!ScenarioProbe::ambush(files,mask,expected)) {
            ++failed;
            std::cout<<"different mask "<<mask<<"\n";
        }
    }
    if(!(std::cin>>std::ws).eof())throw std::runtime_error("Unexpected PAL data");
    std::cout<<failed<<" differences in 16 ambush masks\n";
    return failed?1:0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 2;
}
