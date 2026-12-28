#include "vehicle_gyro.hpp"
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=2)return 1;
    const auto t=woj::mission::load_steering_tables(argv[1]);
    woj::mission::VenomActuators a;
    woj::mission::VenomVelocity v;
    woj::mission::VenomAttitude s;
    auto m=woj::mission::steering::heading_matrix(t,0);
    v.hover={1758,20000,5}; // Already cycling in the controller fixture.
    unsigned seed=1;
    int pad,dt,clock=20000;
    while(std::cin>>pad>>dt) {
        const int previous=a.previous_pad;
        a.update(pad,clock);
        v.update(t,a,m,s.pitch,s.bank,pad,previous,clock,seed);
        s.controls(pad,previous,clock,dt);
        m=s.orient(t,a,v.side_bank,v.bank_limit,dt);
        std::cout<<a.throttle<<' '<<a.saved_reverse<<' '<<a.mode<<' '<<a.grade<<' '<<a.strafe<<' '<<a.lift<<' '
                 <<a.side<<' '<<a.previous_side<<' '<<a.forward_release<<' '<<a.reverse_release;
        for(auto n:v.velocity)std::cout<<' '<<n;
        for(auto n:m)std::cout<<' '<<n;
        std::cout<<' '<<s.yaw<<' '<<s.pitch<<' '<<s.bank<<' '<<s.pitch_rate<<' '<<s.rotor<<' '<<s.yaw_step
                 <<' '<<v.hover.period<<' '<<v.hover.start<<' '<<v.hover.strength<<' '<<v.saved_vertical<<' '<<v.lifting<<' '<<seed<<'\n';
        clock+=dt;
    }
}
