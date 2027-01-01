#pragma once
#include "steering.hpp"

namespace woj::mission::steering {
// MAING 8007f2bc omits the environment body for three special craft
// and the four cargo-link profiles. Their actor-pair components are separate.
inline bool urban_environment_body(int type) {
    switch(type) {
    case 233: case 234: case 235:
    case 249: case 163: case 190: case 121: return false;
    default: return type>=0;
    }
}
// MAING 80075444 reflects the component directed into a surface in the local frame.
inline Vector aircraft_contact_velocity(Vector velocity,Vector normal,bool dead=false,Vector drift={}) {
    for(int i=0;i<3;++i)velocity[i]-=drift[i];
    int inward=0;
    for(int i=0;i<3;++i)inward+=int((std::int64_t(velocity[i])*normal[i])>>14);
    for(int i=0;i<3;++i) {
        const int projected=normal[i]*inward/16384;
        velocity[i]-=projected+projected/(dead?4:2);
        velocity[i]+=drift[i];
    }
    return velocity;
}
}
