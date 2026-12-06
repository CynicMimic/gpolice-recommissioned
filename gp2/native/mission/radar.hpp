#pragma once
#include "steering.hpp"
#include "target_hud.hpp"
#include <array>
#include <optional>

namespace woj::mission {

struct RadarPoint {int x=0,y=0;};
struct RadarContact {
    int x=0,y=0,base_y=0,side=3,echo=0;
    bool aircraft=false,selected=false,objective=false,prop=false;
    std::array<int,3> dot_colour() const {
        auto colour=side==3 ? std::array<int,3>{255,255,255} : target_colour(side);
        if(!aircraft)for(auto& c:colour)c/=2;
        return colour;
    }
    std::array<int,3> echo_colour() const {
        return {side>=2 ? echo : 0,side==1 || side==3 || side==4 ? echo : side==6 ? echo/2 : 0,
                side==0 || side==3 ? echo : 0};
    }
};
struct UrbanRadar {
    int last_clock=0,angle=0,altitude=0;
    std::array<RadarPoint,4> sweep{};
    std::array<RadarPoint,3> bearing{};
    bool has_bearing=false;
    std::optional<steering::Vector> waypoint_local;
    std::vector<RadarContact> contacts;

    // GAMEGYRO 80109748 and GAMERAPT 8010b338. The fan and its trailing
    // edge advance once per HUD field, independent of OpenGL redraws.
    void advance(const SteeringTables& tables,int clock) {
        angle=last_clock>0 ? std::int16_t(angle+(clock-last_clock)*1800/32) : 0;
        last_clock=clock;
        const int c=tables.cosine(angle),s=tables.sine(angle);
        const int t=tables.cosine(angle-7640),u=tables.sine(angle-7640);
        sweep={{{160+c*47/16384,52+s*14/16384},{160+c/8192,52+s/8192},
                {160+t*48/16384,52+u*15/16384},{160+t/8192,52+u/8192}}};
        contacts.clear();
        has_bearing=false;
    }

    // GP3DGR 800dd774..800dda14. Scale in two stages around the yaw-only
    // Q12 renderer transform, including the narrowing before the final shift.
    static std::optional<RadarPoint> project(int dx,int dz,int cosine,int sine) {
        const int x=dx>>3,z=dz>>3;
        if(std::abs(x)>32767 || std::abs(z)>32767 || x*x+z*z>=0x3f000000)return {};
        const int side=std::int16_t((x*cosine-z*sine)>>12)>>9;
        const int front=std::int16_t((x*sine+z*cosine)>>12)>>9;
        return RadarPoint{side*48/66,-front*15/66};
    }

    void distant(const SteeringTables& tables,int dx,int dz,int yaw,int clock) {
        if(clock%512<=100)return;
        // The direction is relative to the player heading, also in chase view.
        const int a=tables.polar(dz,dx).angle-yaw;
        const int x=tables.sine(a)*50/16384,y=-tables.cosine(a)*17/16384;
        bearing={{{160+x+x/4,52+y+y/4},
                  {160+tables.sine(a+1024)*50/16384,52-tables.cosine(a+1024)*17/16384},
                  {160+tables.sine(a-1024)*50/16384,52-tables.cosine(a-1024)*17/16384}}};
        has_bearing=true;
    }

    void add(const SteeringTables& tables,RadarPoint point,int height,int altitude,int side,
             bool aircraft,bool selected,bool objective,bool prop) {
        RadarContact blip;
        blip.x=160+point.x;
        blip.y=blip.base_y=52+point.y;
        blip.side=side;
        blip.aircraft=aircraft;
        blip.selected=selected;
        blip.objective=objective;
        blip.prop=prop;
        if(aircraft) {
            blip.base_y-=altitude;
            blip.y=blip.base_y-height/4096;
        } else {
            const int direction=tables.polar(point.x*16384,point.y*16384).angle;
            if(direction<angle && direction>angle-16384)blip.echo=(direction+16384-angle)*255/16384;
        }
        contacts.push_back(blip);
    }
};

} // namespace woj::mission
