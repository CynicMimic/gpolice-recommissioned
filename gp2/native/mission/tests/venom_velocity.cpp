#include "vehicle_gyro.hpp"
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=2)return 1;
    auto tables=woj::mission::load_steering_tables(argv[1]);
    woj::mission::VenomActuators a;
    woj::mission::VenomVelocity m;
    woj::mission::steering::Matrix basis;
    int pitch,bank,pad,previous,clock; unsigned seed;
    while(std::cin>>a.throttle>>a.mode>>a.grade>>a.strafe>>a.lift>>pitch>>bank>>pad>>previous>>clock>>seed) {
        for(auto& v:m.velocity)std::cin>>v;
        for(auto& v:basis)std::cin>>v;
        std::cin>>m.hover.period>>m.hover.start>>m.hover.strength>>m.saved_vertical>>m.lifting;
        m.update(tables,a,basis,pitch,bank,pad,previous,clock,seed);
        for(int v:m.velocity)std::cout<<v<<' ';
        std::cout<<m.local_surge<<' '<<bank<<' '<<m.side_bank<<' '<<m.bank_limit<<' '
                 <<m.hover.period<<' '<<m.hover.start<<' '<<m.hover.strength<<' '
                 <<m.saved_vertical<<' '<<m.lifting<<' '<<seed<<'\n';
    }
}
