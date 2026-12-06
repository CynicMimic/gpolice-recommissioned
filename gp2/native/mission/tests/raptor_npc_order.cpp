#include "../vehicle_raptor_npc.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) {
    if(argc!=2)return 2;auto t=load_steering_tables(argv[1]);
    RaptorMotion m;RaptorNavigation n;steering::Vector delta;int limit,now,peer;unsigned blocked;
    while(std::cin>>m.mode) {
        std::cin>>m.heading>>m.direction_mode>>m.movement_direction>>m.forward_command>>m.speed>>m.jet_charge
            >>n.bias>>n.obstacles>>n.previous_obstacles>>n.height_delta>>n.jump_type>>n.jump_clock>>n.landing_clock;
        for(int& v:delta)std::cin>>v;std::cin>>limit>>now>>peer>>blocked;
        n.order(m,t,delta,limit,now,peer,blocked);
        std::cout<<m.mode<<' '<<m.heading<<' '<<m.direction_mode<<' '<<m.movement_direction<<' '<<m.forward_command<<' '<<m.jet_charge<<' '
            <<n.bias<<' '<<n.obstacles<<' '<<n.previous_obstacles<<' '<<n.height_delta<<' '<<n.jump_clock<<'\n';
    }
}
