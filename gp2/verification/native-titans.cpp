// Compare loss of the last Titan pair with the S12 return list in retail-titans.py.
#include "mission_files.hpp"
#include "flight.hpp"
#include "world.hpp"

#include <array>
#include <iostream>
#include <stdexcept>

namespace woj::mission {
struct ScenarioProbe {
    static void run(const MissionFiles& files,const FlightWorld& world,unsigned mask) {
        Scenario s(files.script,files.objectives,files.profiles);
        for(auto& t:s.triggers)t.armed=false;
        s.fired.clear();
        s.world_=&world;
        const Vec3 tunnel{2441216,25170,5330944};
        auto enter=[&](int i,int a,int b,unsigned time) {
            s.action_clock_=time;
            s.event_first=a;s.event_second=b;
            s.fire(i);
            s.action_clock_.reset();
        };
        // Supply proximity lists and the inside position. No actor steering.
        s.actors[4].position=tunnel;
        enter(56,4,78,1412500);
        enter(63,4,76,1421500);
        if(!s.triggers[58].armed || !s.triggers[70].armed || s.flag(33))
            throw std::runtime_error("Invalid S12 starting conditions");
        constexpr std::array ids{31,32,22,23,20,21};
        for(int n:ids)if(!s.actors[n].active)throw std::runtime_error("Missing gunboat");
        for(unsigned i=0;i<ids.size();++i)if(mask & (1u<<i)) {
            auto& a=s.actors[ids[i]];
            a.active=false;a.destroyed=true;
            s.actorConditionChanged(10,ids[i]);
            s.tick(.02,tunnel);
        }
        const int before=s.flag(33);
        const int armed=s.triggers[60].armed;
        if(!s.triggers[70].armed)throw std::runtime_error("Early exit");
        if(mask==0) {
            std::cerr<<"Dome 0";
            for(int z:{5898239,5898240,6029311,6029312}) {
                s.actors[4].position={2421627,31550,double(z)};
                std::cerr<<" "<<s.matches(s.triggers[70]);
            }
            std::cerr<<"\n";
        }
        s.tick(.02,{2421627,31550,6029312});
        if(!s.triggers[70].fired)throw std::runtime_error("Missing E70");
        const int after=s.flag(33);
        for(int n:ids)if(s.actors[n].active)throw std::runtime_error("Gunboat survived the exit");
        std::cout<<mask<<" "<<before<<" "<<armed<<" "<<after;
        for(int e:s.fired)if(e==70 || (e>=58 && e<=62))std::cout<<" "<<e;
        std::cout<<"\n";
    }
};
}

int main(int argc,char** argv) try {
    using namespace woj::mission;
    if(argc!=2)throw std::runtime_error("Expected S12 import");
    const auto files=load_mission_files(argv[1]);
    FlightWorld world;
    const auto scene=load_world(std::filesystem::path(argv[1])/"world.bin");
    for(const auto& region:scene.regions)world.dome_domains.push_back(region.domain);
    for(unsigned mask=0;mask<64;++mask)ScenarioProbe::run(files,world,mask);
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 1;
}
