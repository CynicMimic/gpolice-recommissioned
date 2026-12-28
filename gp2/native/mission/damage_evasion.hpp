#pragma once
#include "steering.hpp"

namespace woj::mission::steering {
// MAING 80074c50 and 80079508. An aircraft can interrupt an order
// after losing more than its profile threshold since the previous dodge.
struct DamageEvasion {
    int threshold=65535, prior_hull=0, mode=0, next=0, end=0;
    unsigned generation=0;
    Vector goal{};

    void start(int remaining,int skill,unsigned order,int when,unsigned& seed) {
        if(skill<1 || skill>3 || remaining<=0 || prior_hull-remaining<=threshold || (mode && generation==order))return;
        prior_hull=remaining;
        generation=order;
        int roll=next_random(seed);
        roll+=next_random(seed);
        mode=12+roll%(skill==3?6:5);
        const int duration=3000*(4-skill);
        end=when+duration+next_random(seed)%duration+((mode==12 || mode==17)?0:4000);
        next=when;
    }

    // 800796cc–8007aa00 select a new local course on timeout. A course
    // change consumes a callback before flight toward that point begins.
    void choose(const SteeringTables& t,const Actor& a,int when,unsigned& seed) {
        const int skill=a.departure;
        auto draw=[&](int range){return next_random(seed)%range;};
        int yaw=0,pitch=0;
        if(mode==12) {
            const int y=4000+3000*skill,p=skill==1?3000:skill==2?7000:10000;
            const int d=skill==1?1600:skill==2?1100:700;
            yaw=draw(2*y)-y;
            pitch=draw(2*p)-p;
            next=when+d+draw(d);
        } else if(mode==17) {
            const int y=4192+2000*skill,p=10384+2000*skill,d=3000-500*skill;
            const bool right=draw(2);
            yaw=(right?1:-1)*(y+draw(skill==2?16384:24575-y));
            pitch=draw(p+16383)-p;
            next=when+d+draw(d);
        } else {
            next=when+1000+500*skill+draw(500*skill);
            if(mode==13 || mode==14) {
                const int angle=2000+2000*skill;
                yaw=(mode==13?-1:1)*(angle+draw(skill==3?8192:angle));
                if(skill==2)pitch=draw(2000)-1000;
                if(skill==3)pitch=draw(4096)-2048;
            } else {
                if(skill>1)yaw=draw(2000*(skill-1))-1000*(skill-1);
                const int angle=1000+2000*skill;
                pitch=(mode==15?-1:1)*(angle+draw(angle));
            }
            mode=mode<=14?27-mode:31-mode; // alternate left/right or up/down
        }
        // 8007efac rotates the forward basis, then scales it by 200000.
        const int sy=t.sine(yaw),cy=t.cosine(yaw),sp=t.sine(pitch),cp=t.cosine(pitch);
        for(int i=0;i<3;++i) {
            const int z=(a.orientation[i]*sy+a.orientation[6+i]*cy)>>14;
            const int forward=(z*cp-a.orientation[3+i]*sp)>>14;
            goal[i]=a.position[i]+int((std::int64_t(forward)*200000)>>14);
        }
    }
};
}
