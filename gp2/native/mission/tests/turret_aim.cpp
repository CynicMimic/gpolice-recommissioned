#include "vehicle_turret.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char**argv) {
    if(argc!=2)return 2;
    const auto t=load_steering_tables(argv[1]);
    steering::Vector p,q,v;int heading;
    while(std::cin>>p[0]>>p[1]>>p[2]>>q[0]>>q[1]>>q[2]>>v[0]>>v[1]>>v[2]>>heading) {
        const auto a=paired_turret_aim(t,p,q,v,heading);
        std::cout<<a.yaw<<' '<<a.pitch<<' '<<a.range<<'\n';
    }
}
