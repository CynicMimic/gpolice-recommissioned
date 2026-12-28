#pragma once
#include "collision.hpp"
#include "steering.hpp"
#include <functional>
namespace woj::mission {
inline steering::Vector dome_corridor(const CollisionGate& gate) {
    auto point=gate.position;const int heading=((gate.yaw+8192)>>14)&3;
    point[1]+=10240;point[heading&1?0:2]+=heading>=2?-229376:229376;
    return point;
}
// MAING 80098328. Crossing tests shrink the vertical extent by 1000.
inline steering::Vector dome_corridor_half(const CollisionGate& gate) {
    steering::Vector half{gate.width*32768,31480,gate.width*32768};
    half[((gate.yaw+8192)>>14)&1 ? 0 : 2]=65536;
    return half;
}
inline int raptor_gate_region(const std::vector<CollisionGate>& gates,int region,steering::Vector position,
                              const steering::Matrix& body) {
    for(auto it=gates.rbegin();it!=gates.rend();++it) {
        const auto& gate=*it;if(!gate.open || gate.source==gate.destination)continue;
        const auto center=dome_corridor(gate);const int heading=((gate.yaw+8192)>>14)&3,axis=heading&1?0:2;
        steering::Vector half{gate.width*32768,30480,gate.width*32768};half[axis]=65536;
        if(std::abs(center[0]-position[0])>half[0] || std::abs(center[1]-position[1])>half[1] ||
           std::abs(center[2]-position[2])>half[2])continue;
        if((heading<2 && body[6+axis]>0) || (heading>=2 && body[6+axis]<0))region=gate.destination;
    }
    return region;
}
// MAING 800988e4: first shortest route in reverse gate-registration order.
inline int dome_route(const std::vector<CollisionGate>& gates,int source,int destination,int count) {
    struct Route {int index=-1,depth=11;};
    std::function<Route(int,int,int)> visit=[&](int from,int previous,int remaining) {
        Route best;int depth=10;
        for(int i=int(gates.size())-1;i>=0;--i) {
            const auto& gate=gates[i];if(gate.source!=from)continue;
            if(gate.destination==destination)return Route{i,1};
            if(remaining>1 && gate.destination!=from && gate.destination!=previous) {
                const auto child=visit(gate.destination,from,remaining-1);
                if(child.depth<depth){depth=child.depth;best.index=i;}
            }
        }
        best.depth=depth+1;return best;
    };
    return source==destination?-1:visit(source,source,count-1).index;
}
}
