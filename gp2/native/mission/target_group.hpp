#pragma once
#include "steering.hpp"
namespace woj::mission::steering {
struct GroupTarget {int id=-1;bool waypoint=false,active=false,destroyed=false;};
inline int group_target(const std::vector<GroupTarget>& members,unsigned& seed) {
    const int start=next_random(seed);
    for(std::size_t i=0;i<members.size();++i) {
        const auto& target=members[(start+i)%members.size()];
        if(target.id>=0 && (target.waypoint || (target.active && !target.destroyed)))return target.id;
    }
    return -1;
}
}
