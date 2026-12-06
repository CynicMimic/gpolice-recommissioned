#include "steering.hpp"
#include "vehicle.hpp"

#include <iostream>

using namespace woj::mission;

template<typename A> static void output(const A& values) {
    for(auto value:values) std::cout<<value<<' ';
}

int main(int argc,char** argv) {
    if(argc!=2) return 2;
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
            controller.update(tables,pad,elapsed);
            output(controller.velocity);
            output(controller.basis);
            output(controller.rates);
            output(controller.ramp);
            output(controller.local);
            std::cout<<controller.mode<<' '<<controller.forward_accel<<'\n';
        }
    }
}
