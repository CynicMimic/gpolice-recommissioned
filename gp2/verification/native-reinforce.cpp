// Compare repeated S13 removals with retail-reinforce.py.
#include "mission_files.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace woj::mission {
struct ScenarioProbe {
    static int sequence(const MissionFiles& files,int test) {
        Scenario s(files.script,files.objectives,files.profiles,nullptr,false,nullptr,1,true);
        for(auto& event:s.triggers)event.armed=false;
        s.fired.clear();
        const auto group=s.members(113);
        if(group!=std::vector<int>{50,51,53,54,70,69} || s.triggers.at(64).test!=19 ||
           s.triggers.at(65).test!=13)throw std::runtime_error("Expected S13");
        for(int id:group)s.actors.at(id).active=false;
        s.action_clock_=761259;
        s.writeFlag(33,false);
        s.activate(64);
        bool initial=s.fired.size()==6 && std::all_of(s.fired.begin(),s.fired.end(),[](int i){return i==64;});
        constexpr std::array<int,4> watch{62,63,67,68};
        if(test>=12)for(int j=0;j<4;++j)
            s.triggers.at(watch[j])={j%2?10u:19u,{113,0},{{15,{1}}}};
        int differences=0;
        for(int step=0;step<16;++step) {
            int row,index,id,silent,armed,n;
            if(!(std::cin>>row>>index>>id>>silent>>armed>>n) || row!=test || step!=index ||
               id!=group[(test+step)%6] || silent!=(test/6+step)%2 || armed<0 || armed>1 || n<1 || n>5)
                throw std::runtime_error("Missing or unordered removal");
            const int clock=762259+step*1000;
            std::vector<int> expected;
            while(n--) {
                int event,subject,tick;
                if(!(std::cin>>event>>subject>>tick) || event<62 || event>68 || event==66 ||
                   subject!=(event==65?-1:id) || tick!=clock)
                    throw std::runtime_error("Malformed PAL event");
                expected.push_back(event);
            }
            s.fired.clear();
            s.action_clock_=clock-1;
            if(test>=12)for(int event:watch)s.activate(event);
            auto& actor=s.actors.at(id);
            bool ready=actor.active && s.fired.empty();
            actor.active=false;
            actor.destroyed=!silent;
            s.action_clock_=clock;
            s.actorConditionChanged(silent?19:10,id);
            if(!initial || !ready || s.fired!=expected || !s.triggers[64].armed ||
               s.triggers[65].armed!=bool(armed) || !actor.active || actor.target!=4 || actor.order!=2 ||
               actor.steering.activation_clock!=clock || s.flag(33)!=(step>=3))++differences;
        }
        return differences;
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)throw std::runtime_error("Expected S13 import directory");
    const auto files=load_mission_files(argv[1]);
    int failed=0;
    for(int i=0;i<24;++i)failed+=ScenarioProbe::sequence(files,i);
    if(!(std::cin>>std::ws).eof())throw std::runtime_error("Unexpected reference data");
    std::cout<<failed<<" differences in 384 removals\n";
    return failed?1:0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 2;
}
