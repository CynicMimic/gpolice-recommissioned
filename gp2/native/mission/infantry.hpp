#pragma once
#include "steering.hpp"
#include <algorithm>

namespace woj::mission::steering {
// GP3DGR power-suit state at +154..165. Its animation is a sequence of
// authored SHP meshes, not an interpolated skeletal walk.
struct Infantry {
    int animation_clock=0,phase=0,jump_velocity=0,recovery=0;
    bool jumping=false,immobilized=false,blocked=false,has_enemy=false;
    void jump(int& speed,unsigned& seed) {
        speed=2000;jumping=true;jump_velocity=next_random(seed)%3000+3000;
    }
    void airborne(int& speed,int near_target,Vector landing,unsigned& seed) {
        if(jump_velocity>256)jump_velocity-=256;
        if(near_target==1 || near_target==2)jump_velocity=-512;
        if(jump_velocity<256 && *std::min_element(landing.begin(),landing.end())<500) {
            jump_velocity=0;jumping=false;speed=512;return;
        }
        speed=near_target==2?0:2000;
        const bool up=next_random(seed)%2;
        jump_velocity=std::int16_t(jump_velocity+(up?1:-1)*int(next_random(seed)%100));
    }
    void animate(int forward,int now) {
        if(forward) {
            if(!jump_velocity && (1000-forward)/8<now-animation_clock) {
                phase=std::uint8_t(phase+1);if(phase>3)phase=0;animation_clock=now;
            }
        } else if(now-animation_clock>128) {phase=0;animation_clock=now;}
        if(jumping)phase=4;
    }
    int model(int base) const {
        return base+(phase==4?6:phase==5?4:phase==7?5:phase<=3?phase:0);
    }
};
}
