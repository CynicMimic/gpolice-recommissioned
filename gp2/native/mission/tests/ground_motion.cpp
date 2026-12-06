#include "../ground_motion.hpp"
#include <iostream>
int main(int argc,char**argv) {
    if(argc!=2)return 2;auto t=woj::mission::load_steering_tables(argv[1]);
    using namespace woj::mission::steering;
    GroundMotion m;Vector delta,normal;int target,turret,stop,ground,weight;unsigned blocked;
    while(std::cin>>m.speed) {
        std::cin>>m.cruise>>m.maximum>>m.yaw>>m.roll>>m.pitch>>m.clearance>>m.peak_speed>>m.obstacles>>m.grounded;
        for(int& v:m.velocity)std::cin>>v;for(int& v:delta)std::cin>>v;
        std::cin>>target>>turret>>stop>>ground;for(int& v:normal)std::cin>>v;std::cin>>blocked>>weight;
        m.update(t,delta,target,turret,stop,ground,normal,blocked,weight);
        std::cout<<m.speed<<' '<<m.cruise<<' '<<m.yaw<<' '<<m.roll<<' '<<m.pitch<<' '<<m.obstacles<<' '<<m.grounded<<' '<<m.peak_speed;
        for(int v:m.velocity)std::cout<<' '<<v;for(int v:m.orientation)std::cout<<' '<<v;std::cout<<'\n';
    }
}
