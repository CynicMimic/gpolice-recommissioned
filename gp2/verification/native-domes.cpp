// Compare Scenario::matches with supplied MAING 80098d4c results.
#include "scenario.hpp"
#include "flight.hpp"

#include <iostream>
#include <stdexcept>
#include <string>

namespace woj::mission {
struct ScenarioProbe {
    static bool run() {
        Scenario s;
        FlightWorld world;
        s.world_=&world;
        s.objects.resize(1);
        s.objects[0].kind=0;
        s.objects[0].members={0};
        s.actors.resize(1);
        s.actors[0].active=true;

        std::string mission;
        int index,x0,z0,x1,z1,x,y,z,inside;
        int total=0,different=0;
        while(std::cin>>mission>>index>>x0>>z0>>x1>>z1>>x>>y>>z>>inside) {
            if(index<0 || index>=7 || (inside!=0 && inside!=1) || x0>=x1 || z0>=z1)
                throw std::runtime_error("Invalid region sample");
            world.dome_domains.assign(index+1,{});
            world.dome_domains[index]={{double(x0),0,double(z0)},{double(x1),0,double(z1)}};
            s.actors[0].position={double(x),double(y),double(z)};
            bool differs=false;
            for(int selector:{0,1})for(unsigned test:{21u,22u}) {
                Event trigger{};
                trigger.test=test;
                trigger.args={0,index,selector};
                const bool outside=test==22;
                s.custom_required=-1;
                world.space=false;
                if(s.matches(trigger)!=(bool(inside)!=outside))differs=true;
                s.custom_required=0;
                const bool authored=x0<=x && x<=x1 && z0<=z && z<=z1;
                if(s.matches(trigger)!=(authored!=outside))
                    throw std::runtime_error("Custom mission boundary changed");
                world.space=true;
                s.custom_required=-1;
                if(s.matches(trigger)==outside)
                    throw std::runtime_error("Space condition changed");
            }
            different+=differs;
            ++total;
        }
        if(!std::cin.eof() || total!=4753)
            throw std::runtime_error("Expected retail-domes.py output on stdin");
        std::cout<<total<<" samples, "<<different<<" differences\n";
        return different==0;
    }
};
}

int main() try {
    return woj::mission::ScenarioProbe::run() ? 0 : 1;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 1;
}
