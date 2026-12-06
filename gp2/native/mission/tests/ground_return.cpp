#include "../ground_return.hpp"
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    auto tables=woj::mission::load_steering_tables(argv[1]);
    woj::mission::steering::Vector position,target;
    int speed,cruise,yaw,turret,lane,surface,clearance;
    while(std::cin>>position[0]) {
        std::cin>>position[1]>>position[2];for(int& v:target)std::cin>>v;
        std::cin>>speed>>cruise>>yaw>>turret>>lane>>surface>>clearance;
        auto r=woj::mission::steering::ground_return(tables,position,target,speed,cruise,yaw,turret,lane,surface,clearance);
        std::cout<<r.speed<<' '<<r.yaw<<' '<<r.interval<<' '<<r.heading<<' '<<r.remaining<<' '<<r.joined<<' '<<r.rejected;
        for(int v:r.velocity)std::cout<<' '<<v;
        for(int v:r.endpoint)std::cout<<' '<<v;
        std::cout<<'\n';
    }
}
