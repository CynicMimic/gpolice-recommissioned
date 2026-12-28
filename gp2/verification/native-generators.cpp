// Controlled B08 contacts and deadlines supplied by retail-generators.py.
#include "mission_files.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace woj::mission {
struct ScenarioProbe {
    static bool run(const MissionFiles& files,const std::array<int,3>& order,int arm,
                    const std::vector<int>& events,const std::vector<int>& times) {
        Scenario s(files.script,files.objectives,files.profiles);
        s.fired.clear();
        for(int i:{53,54,55})
            if(!s.actors.at(i).active || s.actors[i].hull!=1500 || s.actors[i].actor_class!=6)
                throw std::runtime_error("Expected active generators");
        // Appended timer actions record the clock inherited by each event.
        const int timer=int(s.triggers.size());
        for(std::size_t i=0;i<events.size();++i) {
            s.triggers.push_back({38,{10000},{}});
            s.triggers.at(events[i]).actions.push_back({0,{timer+int(i)}});
        }
        auto subscribe=[&] {
            s.action_clock_=arm;
            s.event_first=4;s.event_second=44;
            s.fire(11);
            s.action_clock_.reset();
        };
        auto at=[&](int field) {
            s.fields_=field;
            s.updatePlaced();
        };
        if(arm==13500)subscribe();
        constexpr int start[]{1257,1784,2118};
        bool ok=true;
        for(int slot=0;slot<3;++slot) {
            const int id=order[slot],field=start[slot];
            if(slot==2)for(int f:{1979,1988,2075,2112}) {
                at(f);
                s.damage(id,100);
            }
            at(field);
            const int due=int(s.source_clock())+800;
            s.damage(id,10);
            const auto& a=s.actors.at(id);
            ok &= a.hull==(slot==2?1090:1490);
            for(int offset:{0,1,2,3,slot==2?3:4}) {
                at(field+offset);
                s.damage(id,1000,-1,false,true);
                ok &= a.active && a.death_until==due;
            }
            at(field+38);
            ok &= a.active && a.death_until==due;
            if(slot==2 && arm==due-1)subscribe();
            at(field+39);
            ok &= !a.active && a.destroyed;
        }
        if(arm==46000)subscribe();
        if(s.fired!=events)return false;
        for(std::size_t i=0;i<events.size();++i) {
            const auto& t=s.triggers[timer+i];
            if(!t.armed || t.due!=times[i]+10000)return false;
        }
        return ok;
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)throw std::runtime_error("Expected B08 import directory");
    auto files=load_mission_files(argv[1]);
    std::array<int,3> order{53,54,55};
    int failed=0;
    do {
        for(int arm:{13500,44853,46000}) {
            std::array<int,3> ids{};
            int supplied;
            if(!(std::cin>>ids[0]>>ids[1]>>ids[2]>>supplied) || ids!=order || supplied!=arm)
                throw std::runtime_error("Unexpected B08 input order");
            std::vector<int> events(5),times(5);
            for(int i=0;i<5;++i) {
                int who;
                if(!(std::cin>>events[i]>>who>>times[i]))throw std::runtime_error("Missing PAL event");
                const int id=events[i];
                if((id!=11 && id!=12 && id!=19 && id!=23 && id!=27) ||
                   who!=(id==11?4:id==12?-1:53+(id-19)/4) || times[i]<0 || times[i]>46000)
                    throw std::runtime_error("Invalid PAL event");
            }
            if(!ScenarioProbe::run(files,order,arm,events,times))++failed;
        }
    } while(std::next_permutation(order.begin(),order.end()));
    if(!(std::cin>>std::ws).eof())throw std::runtime_error("Unexpected PAL data");
    std::cout<<"18 generator cases, "<<failed<<" differences\n";
    return failed?1:0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 2;
}
