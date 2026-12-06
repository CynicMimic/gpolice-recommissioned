#pragma once
#include "steering.hpp"
#include <cstdlib>
#include <functional>
#include <vector>

namespace woj::mission::steering {
//80074084/80074180: reservations share an X/Z list, independent of altitude.
inline Vector reserve_landing_pad(Vector point,int spacing,const std::vector<Vector>& occupied) {
    if(occupied.empty())return point;
    Vector result=point;
    std::function<bool(int,int,int)> search=[&](int x,int z,int depth) {
        if(!depth) {
            for(const auto& pad:occupied)
                if(std::abs(x-pad[0])<spacing && std::abs(z-pad[2])<spacing)return false;
            result[0]=x;result[2]=z;return true;
        }
        return search(x+spacing,z,depth-1) || search(x,z+spacing,depth-1) ||
               search(x-spacing,z,depth-1) || search(x,z-spacing,depth-1);
    };
    for(int depth=1;!search(point[0],point[2],depth);++depth){}
    return result;
}
}
