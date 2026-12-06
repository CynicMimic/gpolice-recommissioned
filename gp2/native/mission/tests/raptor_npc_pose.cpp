#include "vehicle_raptor.hpp"
#include <iostream>
int main(int argc,char**argv) {
    if(argc!=2)return 1;
    const auto t=woj::mission::load_steering_tables(argv[1]);
    woj::mission::RaptorMotion r;
    auto pose=r.npc_pose(t);
    for(unsigned name:{0x10063,0x10064,0x10068,0x10069,0x1006a,0x1006d,0x1006b,0x1006c,0x1006e,0x1006f}) {
        for(auto x:pose.positions.at(name))std::cout<<x<<' ';
        for(auto x:pose.rotations.at(name))std::cout<<x<<' ';
    }
    std::cout<<'\n';
}
