#pragma once
#include "steering.hpp"
#include <cstdlib>

namespace woj::mission::steering {
struct TransportAttackDecision {bool move=false;Vector point{};};
// MAING8007b944, after target and dome resolution. Transport attacks use a
// hovering firing position, not the gunship pursuit/breakaway state machine.
inline TransportAttackDecision transport_attack(int& state,Vector& destination,Vector position,
                                                  Vector target,bool mutual,int target_height=0) {
    TransportAttackDecision result;
    if(state==0) {
        destination=target;
        if(!mutual) {destination[0]+=15000;destination[1]+=20000+target_height;destination[2]+=15000;}
        state=9;
    } else if(state==9) {
        result={true,destination}; // Original steers before updating the stored point.
        if(std::abs(target[0]-destination[0])>40000 ||
           std::abs(target[1]-(destination[1]-target_height))>40000 ||
           std::abs(target[2]-destination[2])>40000)state=0;
        if(mutual && std::abs(position[0]-target[0])<40000 &&
           std::abs(position[1]-target[1])<40000 && std::abs(position[2]-target[2])<40000)
            destination=position;
    } else if(state>=1 && state<=5)result.move=true; // Departure uses its own direction.
    return result;
}
}
