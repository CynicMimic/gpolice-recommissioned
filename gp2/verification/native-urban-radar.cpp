#include "radar.hpp"
#include <iostream>
using namespace woj::mission;
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    const auto t=load_steering_tables(argv[1]);
    UrbanRadar radar;
    char tag;
    while(std::cin>>tag) {
        if(tag=='S') {
            int last,now,angle;
            std::cin>>last>>now>>angle;
            radar.last_clock=last;radar.angle=angle;radar.advance(t,now);
            std::cout<<radar.angle;
            for(auto pt:radar.sweep)std::cout<<' '<<pt.x<<' '<<pt.y;
        } else if(tag=='P') {
            int dx,dz,c,s;
            std::cin>>dx>>dz>>c>>s;
            const auto p=UrbanRadar::project(dx,dz,c,s);
            std::cout<<int(!p)<<' '<<(p?p->x:0)<<' '<<(p?p->y:0);
        } else if(tag=='B') {
            int dx,dz,yaw,clock;
            std::cin>>dx>>dz>>yaw>>clock;
            radar.has_bearing=false;
            radar.distant(t,dx,dz,yaw,clock);
            std::cout<<int(radar.has_bearing);
            if(radar.has_bearing)for(auto pt:radar.bearing)std::cout<<' '<<pt.x<<' '<<pt.y;
        } else if(tag=='M') {
            int x,y,angle,height,altitude,side,air,selected,objective,prop;
            std::cin>>x>>y>>angle>>height>>altitude>>side>>air>>selected>>objective>>prop;
            radar.angle=angle;radar.contacts.clear();
            radar.add(t,{x,y},height,altitude,side,air,selected,objective,prop);
            const auto& mark=radar.contacts.front();
            std::cout<<mark.x<<' '<<mark.y<<' '<<mark.base_y<<' '<<int(mark.echo>180);
            for(auto c:mark.dot_colour())std::cout<<' '<<c;
            for(auto c:mark.echo_colour())std::cout<<' '<<c;
        } else return 2;
        std::cout<<'\n';
    }
}
