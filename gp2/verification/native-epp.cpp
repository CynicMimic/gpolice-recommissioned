// Compare the native aircraft damage handler to the original four-step EPP fixture.
#include "mission_files.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char** argv) try {
    if(argc!=2) return 2;
    const auto files=load_mission_files(argv[1]);
    Scenario scenario(files.script,files.objectives,files.profiles);
    auto& a=scenario.actors.at(8);
    // The original fixture begins after this patrol actor has deployed with a waypoint order.
    a.active=true; a.order=4; a.target=7;
    struct State {int hull,resistance,order;bool disabled;};
    const State expected[]={{2000,2000,4,false},{1800,1800,4,false},
                            {1799,800,4,false},{1798,-1,9,true}};
    for(int i=0;i<4;++i) {
        if(i) scenario.damage(8,i==1?200:1,-1,i>=2);
        const auto& row=expected[i];
        if(a.hull!=row.hull || a.epp_resistance!=row.resistance || a.disabled!=row.disabled ||
           a.order!=row.order || a.target!=7) throw std::runtime_error("Aircraft EPP disagreement at step "+std::to_string(i));
    }
    std::cout<<"All four original aircraft hull, EPP resistance, disable and target states matched\n";
} catch(const std::exception& e) {std::cerr<<e.what()<<"\n";return 1;}
