#pragma once

#include "vehicle.hpp"
#include <algorithm>
#include <cstdlib>

namespace woj::mission {

struct EngineSetting {
    int volume=0,pitch=256;
    bool positional=true;
};

// The cockpit HUD captures set view 2. Rhino also preserves its prior pan in view 6.
inline EngineSetting player_engine_setting(PlayerVehicle craft,int drive,int grade,int mode,int view,bool starting) {
    if(craft==PlayerVehicle::raptor)return {};
    if(starting)return {craft==PlayerVehicle::rhino ? 50 : 140,256};
    const bool boosted=mode==2 || mode==3 || mode==5 || mode==6;
    const int magnitude=std::abs(drive);
    if(craft==PlayerVehicle::corsair) {
        const int volume=drive>15000 ? 255 : 32+std::max(0,drive)*164/15000;
        return {volume,256};
    }
    if(craft==PlayerVehicle::rhino) {
        const int volume=std::min(230,std::max(220,magnitude*255/8000)+(boosted ? 20 : 0));
        const int pitch=std::max(60,magnitude*86/8000);
        return {view==2 ? volume/2 : volume, drive<0 ? pitch*3/2 : pitch,view!=2 && view!=6};
    }
    EngineSetting sound;
    if(grade==2) {
        sound.pitch=220+magnitude*70/200;
        sound.volume=45+magnitude*83/200;
    } else if(grade==1 || drive>0) {
        sound.pitch=256+drive*34/200;
        sound.volume=60+drive*68/200;
    } else {
        sound.pitch=256-magnitude*36/100;
        sound.volume=60-magnitude*15/100;
    }
    if(view==2)sound.volume/=2;
    if(boosted)sound.volume=sound.volume*3/2;
    sound.volume&=255;
    return sound;
}

} // namespace woj::mission
