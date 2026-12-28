#include "steering.hpp"
#include "vehicle.hpp"

#include <iostream>
#include <string_view>

using namespace woj::mission;

template<typename A> static void output(const A& values) {
    for(auto value:values) std::cout<<value<<' ';
}

int main(int argc,char** argv) {
    const bool relative=argc==3 && std::string_view(argv[2])=="--relative";
    if(argc!=2 && !relative) return 2;
    const auto tables=load_steering_tables(argv[1]);
    int heading,phase,count;
    while(std::cin>>heading>>phase>>count) {
        CorsairMotion controller;
        controller.normalizations=phase;
        controller.basis=steering::heading_matrix(tables,heading);
        for(int i=0;i<count;++i) {
            unsigned pad;
            int elapsed;
            if(!(std::cin>>pad>>elapsed)) return 2;
            CorsairMotion::Vector drift{};
            if(relative && !(std::cin>>drift[0]>>drift[1]>>drift[2]))return 2;
            controller.update(tables,pad,elapsed,drift);
            output(controller.velocity);
            output(controller.basis);
            output(controller.rates);
            output(controller.ramp);
            output(controller.local);
            std::cout<<controller.mode<<' '<<controller.forward_accel<<'\n';
        }
    }
}
