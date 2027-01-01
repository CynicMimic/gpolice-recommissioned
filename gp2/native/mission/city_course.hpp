#pragma once

#include "flight.hpp"
#include "steering.hpp"
#include <algorithm>

namespace woj::mission {
// GP3DGR 800deedc uses the grid after city loading has added a coarse
// cell on each side. This changes flight goals, not dome ownership or
// the collision walls. A whole point passes the first test when both
// coarse indices are in [0, count], including the last index.
inline void limit_city_goal(const Aabb& bounds,steering::Vector& goal) {
    constexpr int cell=131072,edge=64*cell;
    const int left=std::max(0,int(bounds.min.x)-cell);
    const int near_z=std::max(0,int(bounds.min.z)-cell);
    const int right=std::min(edge,int(bounds.max.x)+cell);
    const int far_z=std::min(edge,int(bounds.max.z)+cell);
    if(goal[0]>=left && goal[0]<right+cell && goal[2]>=near_z && goal[2]<far_z+cell)return;
    if(goal[0]<left)goal[0]=left+1;
    if(goal[0]>right)goal[0]=right-1;
    if(goal[2]<near_z)goal[2]=near_z+1;
    if(goal[2]>far_z)goal[2]=far_z-1;
}
}
