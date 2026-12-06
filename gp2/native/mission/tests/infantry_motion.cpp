#include "../ground_motion.hpp"
#include <iostream>
int main(int argc,char**argv) {
    if(argc!=2)return 2;auto t=woj::mission::load_steering_tables(argv[1]);
    using namespace woj::mission::steering;
    GroundMotion m;Infantry infantry;unsigned seed;Vector landing;Vector delta,normal;int target,turret,stop,ground,weight;unsigned blocked;
    while(std::cin>>seed) {
        std::cin>>infantry.phase>>infantry.animation_clock>>infantry.jumping>>infantry.jump_velocity>>infantry.recovery>>infantry.immobilized>>infantry.blocked>>infantry.has_enemy;
        for(int& x:landing)std::cin>>x;std::cin>>m.speed;
        std::cin>>m.cruise>>m.maximum>>m.yaw>>m.roll>>m.pitch>>m.clearance>>m.peak_speed>>m.obstacles>>m.grounded;
        for(int& v:m.velocity)std::cin>>v;for(int& v:delta)std::cin>>v;
        std::cin>>target>>turret>>stop>>ground;for(int& v:normal)std::cin>>v;std::cin>>blocked>>weight;
        m.update(t,delta,target,turret,stop,ground,normal,blocked,weight,&infantry,&seed,landing);
        infantry.animate(m.velocity[2],12345);
        std::cout<<m.speed<<' '<<m.cruise<<' '<<m.yaw<<' '<<m.roll<<' '<<m.pitch<<' '<<m.obstacles<<' '<<m.grounded<<' '<<m.peak_speed;
        for(int v:m.velocity)std::cout<<' '<<v;for(int v:m.orientation)std::cout<<' '<<v;std::cout<<' '<<seed<<' '<<infantry.phase<<' '<<infantry.animation_clock<<' '<<infantry.jumping<<' '<<infantry.jump_velocity<<'\n';
    }
}
