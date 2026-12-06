#include "vehicle_turret.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) {
    if(argc!=2)return 2;
    const auto t=load_steering_tables(argv[1]);int heading,yaw,pitch;
    while(std::cin>>heading>>yaw>>pitch) {
        for(bool secondary:{false,true}) {
            auto m=paired_turret_mount(t,{10000,5000,-15000},steering::heading_matrix(t,heading),yaw,pitch,secondary);
            for(int v:m.position)std::cout<<v<<' ';
            for(int v:m.basis)std::cout<<v<<' ';
            for(int v:m.pivot)std::cout<<v<<' ';
        }
        std::cout<<'\n';
    }
}
