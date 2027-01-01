#pragma once

#include "collision.hpp"
#include <cmath>
#include <cstdint>

namespace woj::mission {

// MAING 80098e54 uses the same volume for a watched pilot and the player.
inline bool in_city_gate(const CollisionGate& gate,CollisionVector position) {
    using Wide=std::int64_t;
    const int quadrant=((gate.yaw+8192)>>14)&3;
    const int axis=(quadrant&1)?0:2,across=2-axis;
    auto center=gate.position;
    center[axis]+=quadrant>=2?-229376:229376;
    center[1]+=10240;
    return std::abs(Wide(center[axis])-position[axis])<=65536 &&
           std::abs(Wide(center[1])-position[1])<=30480 &&
           std::abs(Wide(center[across])-position[across])<=Wide(gate.width)*32768;
}

// 80098328 prepends links. 80098e54 visits waiting pilots before the
// player at each link. A callback can close the opposing gate immediately.
template<class Callback,class Visit>
int walk_city_gates(const std::vector<CollisionGate>& gates,int region,
                    CollisionVector position,Callback changed,Visit visit) {
    for(int i=int(gates.size())-1;i>=0;--i) {
        const auto& gate=gates[i];
        visit(i,gate);
        if(gate.source!=region || !gate.open || gate.destination==region)continue;
        if(in_city_gate(gate,position)) {
            region=gate.destination;
            changed(region);
        }
    }
    return region;
}

}
