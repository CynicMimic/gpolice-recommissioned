#pragma once
#include "target_acquisition.hpp"

namespace woj::mission {
// Target-list classification is separate from the mission's Identified bit.
inline bool target_requires_scan(int actor_class,unsigned placement_flags) {
    return ((actor_class==1 || actor_class==3 || actor_class==4 || actor_class==15) && (placement_flags&8)) ||
           (actor_class==6 && (placement_flags&64));
}
inline int target_classification(int actor_class,bool known,int side) {
    const bool craft=actor_class==1 || actor_class==3 || actor_class==4 || actor_class==15;
    return craft && !known?3:side;
}
struct TargetScan {
    int actor=-1,remaining=5000,draw_actor=-1,completed=-1;
    bool initialized=false;
    void begin(bool space) {
        if(!initialized){remaining=space?0:5000;initialized=true;}
        draw_actor=completed=-1;
    }
    // GAMEGYRO 8010a858..8010b0d8; GAMEHAVI 800c1f68..800c2254.
    void visit(const TargetProjection& t,bool known,int current,bool space,int elapsed,
               int aim_x,int aim_y) {
        if(!space && t.excluded)return;
        if(!t.visible){if(actor==t.id){actor=-1;remaining=5000;}return;}
        const bool inside=std::abs(t.x-aim_x)<(space?200:100) && std::abs(t.y-aim_y)<80;
        if(!inside && (space || t.id!=current))return;
        if(known) {
            if(!space && current==t.id){actor=-1;remaining=5000;}
            return;
        }
        if(t.id==current && actor<0)actor=t.id;
        if(actor!=t.id)return;
        draw_actor=t.id;
        if(remaining>=0) {
            remaining-=elapsed;
            if(remaining<0){remaining=5000;completed=t.id;actor=-1;}
        }
    }
    void remove_missing(const std::vector<TargetProjection>& targets) {
        if(actor>=0 && std::none_of(targets.begin(),targets.end(),[&](const auto& t){return t.id==actor;})) {
            actor=-1;remaining=5000;
        }
    }
};
struct TargetHitFeedback {
    int percentage=0,clock=0;
    bool active=false;
    // The target readout compares percentages, including switching targets or
    // switching to the EPP resistance readout. It is not a shot-hit callback.
    void sample(int health,int maximum,int now) {
        if(health<=0)return;
        const int value=health*100/(maximum?maximum:1);
        if(value!=percentage){percentage=value;clock=now;active=true;}
    }
    int age(int now) const {return active && now-clock<=250?now-clock:-1;}
};
} // namespace woj::mission
