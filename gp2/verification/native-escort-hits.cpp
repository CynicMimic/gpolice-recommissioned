// Compare S12 and S20 contacts with retail-escort-hits.py. One synthetic
// attack subscription observes each contact without running mission actions.
#include "mission_files.hpp"
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static void check(const MissionFiles& files,int group,int count) {
        Scenario s(files.script,files.objectives,files.profiles);
        for(auto& event:s.triggers)event.armed=false;
        const int probe=int(s.triggers.size());
        s.triggers.push_back({9,{},{}});
        int previous=-1;
        for(int i=0;i<count;++i) {
            int tag,clock,source,target,blast,amount,hull,resistance,attacks;
            if(!(std::cin>>tag>>clock>>source>>target>>blast>>amount>>hull>>resistance>>attacks) ||
               tag!=group || clock<previous || amount<=0 || (blast!=0 && blast!=1))
                throw std::runtime_error("Invalid escort hit sequence");
            previous=clock;
            const auto& a=s.actors.at(target);
            if(!a.active || (a.actor_class!=1 && a.actor_class!=3) || a.hull<=0 ||
               !s.actors.at(source).active)
                throw std::runtime_error("Expected a live aircraft and attacker at "+std::to_string(clock));
            s.triggers.at(probe)={9,{source,target},{}};
            s.triggers.at(probe).armed=true;
            s.fired.clear();
            s.action_clock_=clock;
            s.damage(target,amount,source,false,blast!=0);
            if(a.hull!=hull || a.epp_resistance!=resistance || int(s.fired.size())!=attacks ||
               (attacks && (s.fired[0]!=probe || s.event_first!=source || s.event_second!=target)))
                throw std::runtime_error("Hull, resistance or notification mismatch at "+std::to_string(clock));
        }
        std::cout<<group<<" "<<count<<" contacts matched\n";
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=3)throw std::runtime_error("Expected S12 and S20 imports");
    ScenarioProbe::check(load_mission_files(argv[1]),1,159);
    const auto supply=load_mission_files(argv[2]);
    ScenarioProbe::check(supply,2,44);
    ScenarioProbe::check(supply,3,44);
    ScenarioProbe::check(supply,4,25);
    if(!(std::cin>>std::ws).eof())throw std::runtime_error("Trailing escort rows");
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
