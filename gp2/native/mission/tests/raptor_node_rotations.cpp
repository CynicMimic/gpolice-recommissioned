#include "vehicle_raptor.hpp"
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=2)return 1;
    auto t=woj::mission::load_steering_tables(argv[1]);
    woj::mission::RaptorMotion r;
    while(std::cin>>r.aim>>r.jet_angle) {
        const auto poses=r.local_rotations(t);
        for(auto name:{0x100d6u,0x100d7u,0x100d9u,0x100dau})
            for(auto v:poses.at(name))std::cout<<v<<' ';
        std::cout<<'\n';
    }
}
