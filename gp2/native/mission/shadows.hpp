#pragma once
// GP1 stencil coverage adapted to GP2's actual mesh submissions. docs/SHADOWS.md.
#include "world.hpp"
#include "display_config.hpp"
#include <memory>
#include <string>

namespace woj::mission {
class StencilShadows {
    struct Impl;
    std::unique_ptr<Impl> impl_;
public:
    struct Stats { unsigned casters=0, receivers=0, triangles=0, draws=0, culled=0, groups=0; };
    explicit StencilShadows(const display::Settings&);
    ~StencilShadows();
    bool available() const;
    const std::string& diagnostic() const;
    bool on() const;
    bool toggle(); // Off at startup toggles to mode 5; never saves settings.
    // Called after the scene camera/projection are installed. No simulation data changes.
    bool begin(Vec3 eye,int draw_distance);
    // Capture only opaque draw ranges. The current modelview gives the exact
    // articulated pose. owner 0 = scenery; category 2 player, 3 mission, 4 traffic, 5 debris.
    // All parts of an owner share a silhouette, ceiling and receiver exclusion.
    // serial identifies one pose() result; copies keep it (docs/SHADOWS.md#cpu-work).
    struct Pose { std::array<double,16> modelview,model;bool world_space;std::uint64_t serial=0; };
    Pose pose() const;
    void capture(const WorldMesh&,unsigned first,unsigned count,std::uint64_t owner,int category,Vec3 origin,
                 bool receiver=true,const Pose* pose=nullptr);
    void finish();
    const Stats& stats() const;
    Stats take_stats(); // this frame's figures, then zero (frame log)
};
}
