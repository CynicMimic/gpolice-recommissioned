#pragma once

#include "flight.hpp"
#include "collision.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace woj::mission::flight_math {

constexpr double step_seconds = 1.0 / 50.0;
constexpr double turn = 6.2831853071795864769;
constexpr double angle_unit = turn / 65536.0;
constexpr double miss = std::numeric_limits<double>::infinity();

inline Vec3 add(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 sub(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 scale(Vec3 v, double s) { return {v.x * s, v.y * s, v.z * s}; }
inline double dot(Vec3 a, Vec3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}
inline double length(Vec3 v) { return std::sqrt(dot(v, v)); }
inline Vec3 unit(Vec3 v) { const double l = length(v); return l > 0 ? scale(v, 1/l) : Vec3{}; }

struct Contact {
    double fraction = miss;
    Vec3 normal;
};

// First outside-to-inside crossing of a segment. Starting on a wall and
// moving along or away from it permits sliding and leaving the surface.
inline Contact box_crossing(Vec3 origin, Vec3 delta, const Aabb& box, Vec3 padding = {}) {
    const std::array<double, 3> p{origin.x, origin.y, origin.z}, d{delta.x,delta.y,delta.z};
    const std::array<double, 3> lo{box.min.x-padding.x,box.min.y-padding.y,box.min.z-padding.z};
    const std::array<double, 3> hi{box.max.x+padding.x,box.max.y+padding.y,box.max.z+padding.z};
    double entry = -miss, exit = miss;
    Vec3 normal;
    for (int axis = 0; axis < 3; ++axis) {
        if (std::abs(d[axis]) < 1e-10) {
            if (p[axis] <= lo[axis] || p[axis] >= hi[axis]) return {};
            continue;
        }
        double near = (lo[axis] - p[axis]) / d[axis];
        double far = (hi[axis] - p[axis]) / d[axis];
        if (near > far) std::swap(near, far);
        if (near > entry) {
            const double side = d[axis] > 0 ? -1 : 1;
            normal = {axis == 0 ? side : 0, axis == 1 ? side : 0, axis == 2 ? side : 0};
            entry = near;
        }
        exit = std::min(exit, far);
        if (entry > exit) return {};
    }
    return entry >= 0 && entry <= 1 ? Contact{entry,normal} : Contact{};
}

inline Contact terrain_crossing(Vec3 origin, Vec3 delta, const FlightWorld& world, Vec3 padding) {
    constexpr double tile = 16384;
    int x = static_cast<int>(std::floor(origin.x/tile));
    int z = static_cast<int>(std::floor(origin.z/tile));
    const int sx = (delta.x > 0)-(delta.x < 0), sz = (delta.z > 0)-(delta.z < 0);
    double next_x = sx ? ((x+(sx>0))*tile-origin.x)/delta.x : miss;
    double next_z = sz ? ((z+(sz>0))*tile-origin.z)/delta.z : miss;
    const double span_x = sx ? tile/std::abs(delta.x) : miss;
    const double span_z = sz ? tile/std::abs(delta.z) : miss;
    const int pad_x = static_cast<int>(std::ceil(padding.x/tile));
    const int pad_z = static_cast<int>(std::ceil(padding.z/tile));
    Contact first;
    for (;;) {
        for (int col = x-pad_x; col <= x+pad_x; ++col) {
            for (int row = z-pad_z; row <= z+pad_z; ++row) {
                const double height = world.ground_height((col+0.5)*tile,(row+0.5)*tile);
                Aabb ground{{col*tile,-1e15,row*tile},{(col+1)*tile,height,(row+1)*tile}};
                const Contact hit = box_crossing(origin,delta,ground,padding);
                if (hit.fraction < first.fraction) first = hit;
            }
        }
        const double next = std::min(next_x,next_z);
        if (next > 1 || next >= first.fraction) return first;
        if (next_x == next) { x += sx; next_x += span_x; }
        if (next_z == next) { z += sz; next_z += span_z; }
    }
}

inline CollisionVector fixed(Vec3 v,double scale=1) {
    return {int(std::lround(v.x*scale)),int(std::lround(v.y*scale)),int(std::lround(v.z*scale))};
}
inline Vec3 world_vec(CollisionVector v,double scale=1) {
    return {v[0]*scale,v[1]*scale,v[2]*scale};
}

inline double retail_projectile_world(const FlightWorld& world,Vec3 origin,Vec3 velocity,
                                      int clock_ticks,int half,Vec3* normal=nullptr,int region=-1,
                                      bool continues=false) {
    if(clock_ticks<=0 || clock_ticks>=CollisionHit::miss) {
        if(normal)*normal={};
        return miss;
    }
    // 800258c0 and 80025cd8 truncate entry times. A continuing straight
    // shot can enter during the last tick of a partial sweep. Include the
    // whole tick in the candidate search, retaining the original contact
    // deadline below. A shot that expires here has no further path.
    const int span=clock_ticks+int(continues);
    const auto hit=world.retail->sweep(region<0?world.region:region,fixed(origin,256),fixed(velocity,256./1040),span,
                                      {half*256,half*256,half*256},false);
    if(normal)*normal=hit.tick<=clock_ticks ? world_vec(hit.normal,1./16384) : Vec3{};
    return hit.tick<=clock_ticks ? double(std::max(0,hit.tick))/clock_ticks : miss;
}

inline double retail_projectile_actor(const CollisionData& data,unsigned projectile_class,
                                      Vec3 start,Vec3 velocity,int ticks,int half,
                                      unsigned target_class,Vec3 target,Vec3 target_speed,Vec3 target_half,
                                      int half_y=-1) {
    const int mode=data.pair_mode(projectile_class,target_class);
    if (!mode) return miss;
    const auto separation=fixed(sub(target,start),256);
    const auto relative=fixed(sub(target_speed,velocity),256./1040);
    const Vec3 extents=add(target_half,{double(half),double(half_y<0?half:half_y),double(half)});
    const int tick=actor_contact_tick(separation,relative,fixed(extents,256),mode==2);
    return tick<=ticks ? double(std::max(0,tick))/ticks : miss;
}

// MAING identifies the shooter's faction in the four original allegiance masks.
inline unsigned projectile_class(unsigned owner) {
    if (owner==1) return 2;
    if (owner&0x0400003c) return 0x40;
    if (owner&0x021e0000) return 0x200000;
    if (owner&0x08000780) return 0x800;
    if (owner&0x8100f001) return 0x10000;
    return 0;
}

inline Contact world_crossing(Vec3 origin, Vec3 delta, const FlightWorld& world, Vec3 padding = {}) {
    if (world.retail) {
        int ticks;
        const auto hit=world.retail->sight(world.region,fixed(origin),fixed(add(origin,delta)),ticks);
        if (hit.tick==CollisionHit::miss) return {};
        return {double(hit.tick)/ticks,world_vec(hit.normal,1./16384)};
    }
    Contact first;
    if (delta.y < 0 && origin.y + delta.y <= world.floor + padding.y) {
        first = {std::max(0.0,(world.floor+padding.y-origin.y)/delta.y), {0,1,0}};
    } else if (delta.y > 0 && origin.y + delta.y >= world.ceiling-padding.y) {
        first = {std::max(0.0,(world.ceiling-padding.y-origin.y)/delta.y), {0,-1,0}};
    }
    if (world.ground_height) {
        const Contact ground = terrain_crossing(origin,delta,world,padding);
        if (ground.fraction < first.fraction) first = ground;
    }
    for (const Aabb& box : world.solids) {
        const Contact hit = box_crossing(origin, delta, box, padding);
        if (hit.fraction < first.fraction) first = hit;
    }
    return first;
}

inline double sphere_crossing(Vec3 start, Vec3 delta, Vec3 center, double radius) {
    const Vec3 offset = sub(start, center);
    const double c = dot(offset, offset) - radius * radius;
    if (c <= 0) return 0;
    const double a = dot(delta, delta), b = dot(offset, delta);
    const double discriminant = b*b - a*c;
    if (b >= 0 || a <= 0 || discriminant < 0) return miss;
    const double fraction = c / (-b + std::sqrt(discriminant));
    return fraction <= 1 ? fraction : miss;
}

} // namespace woj::mission::flight_math
