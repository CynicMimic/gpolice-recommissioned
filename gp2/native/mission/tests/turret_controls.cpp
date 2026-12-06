#include "vehicle_turret.hpp"
#include <iostream>
int main() {
    woj::mission::PairedLaserTurret t;
    int elapsed,yaw,pitch,range;
    while(std::cin>>t.yaw>>t.pitch>>t.yaw_rate>>t.pitch_rate>>t.burst>>t.search_delay
                  >>elapsed>>yaw>>pitch>>range) {
        const int shot=t.update(elapsed,yaw,pitch,range);
        std::cout<<t.yaw<<' '<<t.pitch<<' '<<t.yaw_rate<<' '<<t.pitch_rate<<' '
                 <<t.burst<<' '<<t.search_delay<<' '<<t.release_target<<' '<<shot<<'\n';
    }
}
