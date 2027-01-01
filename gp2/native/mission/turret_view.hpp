#pragma once
#include "world.hpp"

namespace woj::mission {
// MAING stores the drawable for the base of each placed turret. The MOB
// model can name the rotating head, with a smaller bounding sphere.
inline int turret_root_model(const WorldData& world,int tree,int fallback) {
    auto it=world.shape_trees.find(tree);
    if(it==world.shape_trees.end() || it->second.empty())return fallback;
    const auto& base=it->second.front();
    return base.shape && !base.transform?int(base.shape):fallback;
}
}
