#pragma once
#include <cstdint>

namespace woj::mission {
// MAING80089774/80089730: a new event replaces the angular shake, including
// a zero-strength event at the inclusive120000-unit Manhattan boundary.
struct CameraShake {
    int amplitude=0,yaw=0,pitch=0,sign=0;
    bool active=false;
    bool blur_shock=false;
    bool trigger(int strength,int distance) {
        if(distance>120000)return false;
        amplitude=strength-strength*distance/120000;
        yaw=pitch=amplitude;active=true;blur_shock=true;return true;
    }
    // MAING80088ff4..80089128; once per simulation field, never per draw.
    // Original advances the amplitude after deriving the two angular offsets.
    template<class Random> void advance(Random&& random,bool vibration=true) {
        if(!active)return;
        // MAING80089008 checks the pre-decay amplitude, independently of the
        // lower threshold which ends angular movement.
        if(amplitude<101)blur_shock=false;
        if(amplitude<9) {amplitude=yaw=pitch=0;active=false;return;}
        sign=sign==1?-1:1;
        yaw=amplitude*sign;
        pitch=amplitude*((int(random())%256)>128?1:-1);
        amplitude-=amplitude>>3;
        // Two further source draws feed controller vibration, not the camera.
        if(vibration) {random();random();}
    }
};
struct DestructionFlash {
    int start=-1,duration=1500;
    void trigger(int clock,int ticks=1500) {start=clock;duration=ticks;}
    // MAING800abed8/800abf3c, Orion's mode0 (additive white),1500 clocks.
    int intensity(int clock) const {
        const int age=clock-start;
        return start<0 || age<0 || age>=duration?0:255-age*255/duration;
    }
};
}
