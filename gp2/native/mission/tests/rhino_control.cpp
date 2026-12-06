#include "vehicle_road.hpp"
#include <iostream>

using namespace woj::mission;

int main(int argc,char** argv) {
    if(argc!=2)return 2;
    const auto t=load_steering_tables(argv[1]);
    int heading,initial,count;
    while(std::cin>>heading>>initial>>count) {
        RhinoMotion r;
        r.heading=heading;
        const auto m=steering::heading_matrix(t,heading);
        r.velocity={initial*m[6]>>14,0,initial*m[8]>>14};
        r.forward=r.previous_forward=initial;
        for(int i=0;i<count;++i) {
            unsigned pad;
            int dt;
            std::cin>>pad>>dt;
            std::array<RoadProbe,3> ground;
            for(auto& g:ground) {
                std::cin>>g.distance>>g.normal[0]>>g.normal[1]>>g.normal[2];
                g.hit=g.distance>=0;
            }
            r.update(t,pad,dt,ground);
            for(int v:r.velocity)std::cout<<v<<' ';
            for(int v:{r.forward,r.side,r.previous_forward,r.previous_side,r.heading,r.turn_rate,
                       r.wheel,r.ground,r.weight,r.throttle,r.steer,r.front_grip,r.rear_grip,
                       r.force,r.brake,r.mode,r.body_pitch,r.body_roll,r.surface_pitch,r.surface_roll})
                std::cout<<v<<' ';
            for(int v:r.body(t))std::cout<<v<<' ';
            std::cout<<'\n';
        }
    }
}
