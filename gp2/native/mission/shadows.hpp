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
    // cockpit: casters that darkened the cockpit this frame; cockpit_draws: the
    // cockpit pass's share of draws; cockpit_reach: the measured reach of this
    // frame's fixed cockpit in world units, 0 when none is measured. None of
    // them is in the frame log.
    struct Stats { unsigned casters=0, receivers=0, triangles=0, draws=0, culled=0, groups=0, cockpit=0, cockpit_draws=0;
                   double cockpit_reach=0; };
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
    bool supports_city_depth() const;
    void finish(bool city_depth=false);
    // Cockpit shadows (docs/SHADOWS.md#cockpit-shadows). At Medium and above
    // (Setting 3-5) the frame's casters other than the player darken the
    // cockpit where it lies in their column. Call after finish() and after the
    // cockpit's projection is installed. scale is cockpit eye-space units per
    // world unit: the cockpit is mapped about the eye to its size in the world.
    // layout: a number for a cockpit whose geometry is fixed about the eye,
    // the same whenever that geometry is; -1 for one that moves. A fixed
    // cockpit's reach is measured from its first captured frame, and later
    // frames with no caster within it are skipped.
    // Returns false, and later calls do nothing, when no caster can reach it.
    bool cockpit_begin(double scale,int layout=-1);
    // One opaque cockpit range, under the current modelview. painter: drawn
    // without depth in submission order (the completed hull and backdrop).
    // lit: an alpha texture (GL name) for the batch's current texture whose texels
    // at or above 0.5 are lit screen or lamp texels and stay unshaded; 0 for none.
    void cockpit_capture(const WorldMesh&,unsigned first,unsigned count,bool painter,unsigned lit=0);
    void cockpit_finish();
    const Stats& stats() const;
    Stats take_stats(); // this frame's figures, then zero (frame log)
};
}
