#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <set>
#include <vector>

namespace woj::mission {
using CollisionVector = std::array<std::int32_t, 3>;
struct CollisionHit {
    static constexpr int miss = 0x7fffff01;
    int tick = miss;
    CollisionVector normal{}; // Q14
    int kind = 0;             // 1 entering, 2 already inside
    int shape = 0;
    CollisionVector center{};
};

struct CollisionPlane {
    CollisionVector normal;
    int distance;             // Q8
};
struct CollisionVolume {
    int shape;
    mutable CollisionVector center, half;
    int first_plane, plane_count;
    CollisionVector cell;
    int cell_half, cell_kind;
    mutable bool removed = false;
};
struct CollisionGate {
    int source, destination, ordinal;
    CollisionVector position;
    int yaw, ceiling, upper_wall, destination_yaw, width;
    mutable bool open = false, occupied = false;
    int raw_height() const {return (position[1] & ~3) | (!open) | (open || occupied ? 2 : 0);}
    CollisionVector trigger_center() const;
    CollisionVector trigger_half() const;
};
struct DebrisTemplate {
    int shape, radius;
    std::vector<CollisionPlane> planes;
};
struct DebrisSlot {
    int shape=0;
    CollisionVector position{};
    std::array<std::int16_t,9> matrix{16384,0,0,0,16384,0,0,0,16384};
    std::uint16_t flags=0, pitch=0, roll=0, tint=0;
    bool visible=false;
};
struct SteeringTables;
struct CollisionData {
    using PlacementKey=std::array<int,2>;
    mutable std::map<int,std::set<PlacementKey>> removed_placements;
    struct Replacement {int region, index, source; CollisionVolume volume;};
    std::vector<Replacement> replacement_templates;
    mutable std::map<std::pair<int,int>,CollisionVolume> replacements;
    bool set_replacement(int region,int source_shape,int replacement_shape,CollisionVector position) const;
    struct Profile {unsigned tag, touch_mask, events;};
    std::vector<Profile> profiles;
    std::vector<CollisionGate> gates;
    std::vector<std::array<int,4>> orbital_sectors;
    std::vector<DebrisTemplate> debris_templates;
    std::vector<DebrisSlot> debris;
    std::vector<CollisionVolume> debris_volumes;
    CollisionVector debris_camera{};
    bool in_orbital_sector(int region,CollisionVector position) const;
    int orbital_region(CollisionVector pos) const;
    void prime_debris(CollisionVector camera);
    void step_debris(const SteeringTables&,CollisionVector camera,int draw_count,unsigned& seed);

    mutable int boundary_region=-1;
    int cross_gate(int region,CollisionVector position) const;
    void set_gates(int source,int destination,bool open) const;
    CollisionHit gate_entry(int region,CollisionVector pos,CollisionVector velocity,int actor_half,int ticks,int& entered) const;
    void set_gate_occupancy(int source,int ordinal,bool occupied) const;
    // 0 excludes the pair, 1 requires overlap, 2 includes contact.
    int pair_mode(unsigned first,unsigned second) const;
    std::vector<CollisionPlane> planes;
    std::vector<std::vector<CollisionVolume>> regions;
    void restore_instances() const;
    bool set_removed(int region, int shape, CollisionVector position, bool removed) const;
    std::vector<const CollisionVolume*> candidates(int region, CollisionVector lo, CollisionVector hi) const;
    // PAL body component (80025388): Q8 start, half sizes and velocity per original clock tick.
    CollisionHit sweep(int region, CollisionVector start, CollisionVector velocity, int ticks,
                       CollisionVector half, bool ignore_inside) const;
    CollisionHit sight(int region, CollisionVector start, CollisionVector end, int& ticks) const;
    bool visible(int region, CollisionVector start, CollisionVector end) const; // raw world units
};
unsigned craft_collision_class(int actor_class, unsigned cft_flags);
int actor_contact_tick(CollisionVector separation_q8, CollisionVector relative_velocity,
                       CollisionVector combined_half_q8, bool touch);
struct PlayerCollider {
    CollisionVector environment; // raw world half sizes
    int actor_half, damage_speed, damage_scale;
    unsigned actor_class;
};
PlayerCollider player_collider(int model);
CollisionVector impact_velocity(CollisionVector velocity, CollisionVector normal,int model=3038);
CollisionData load_collision(const std::filesystem::path& path);
} // namespace woj::mission
