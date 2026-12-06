#pragma once
#include "steering.hpp"
namespace woj::mission::steering {
// MAING8007abe0..7ac74, state0. Special mine/deployment craft238/263
// have their own earlier branch and are deliberately outside this helper.
inline bool aircraft_lethal_falls(int role,int type,bool space,unsigned& seed) {
    if(space || type==163 || type==190 || type==121 || type==249)return false;
    const bool immediate=(next_random(seed)&1023)<300;
    return role==14 || !immediate;
}
}
