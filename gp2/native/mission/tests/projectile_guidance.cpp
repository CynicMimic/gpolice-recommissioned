#include "steering.hpp"
#include "vehicle.hpp"

#include <iostream>

using namespace woj::mission;

int main(int argc,char** argv) {
    if(argc!=2)return 2;
    const auto tables=load_steering_tables(argv[1]);
    int limit,spread;
    while(std::cin>>limit>>spread) {
        WeaponBasis pose{};
        CorsairMotion::Vector delta{};
        for(auto& component:pose)std::cin>>component;
        for(auto& component:delta)std::cin>>component;
        if(!std::cin)return 3;
        steer_projectile(tables,pose,delta,limit,spread);
        for(int component:pose)std::cout<<component<<' ';
        std::cout<<'\n';
    }
}
