#include "vehicle_gyro.hpp"
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=2)return 1;
    auto t=woj::mission::load_steering_tables(argv[1]);
    woj::mission::VenomAttitude s;
    woj::mission::VenomActuators a;
    int pad,previous,clock,elapsed,side,limit;
    while(std::cin>>s.yaw>>s.pitch>>s.bank>>s.pitch_rate>>s.pitch_start>>s.bank_start>>s.pitch_delta>>s.rotor
          >>a.throttle>>a.grade>>pad>>previous>>clock>>elapsed>>side>>limit) {
        s.controls(pad,previous,clock,elapsed);
        auto m=s.orient(t,a,side,limit,elapsed);
        std::cout<<s.yaw<<' '<<s.pitch<<' '<<s.bank<<' '<<s.pitch_rate<<' '<<s.pitch_start<<' '<<s.bank_start<<' '
                 <<s.pitch_delta<<' '<<s.rotor<<' '<<s.yaw_step;
        for(auto v:m)std::cout<<' '<<v;
        std::cout<<'\n';
    }
}
