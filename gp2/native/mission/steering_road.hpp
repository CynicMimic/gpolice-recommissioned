#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <set>
#include <vector>

namespace woj::mission {
struct CollisionData;
struct RoadMap {
    using Point=std::array<int,3>;
    struct Surface {int tile=0, rotation=0, height=0;};
    struct Cell {Surface lower, upper;};
    struct Region {
        int x0=0,z0=0,width=0,height=0;
        std::vector<Cell> cells;
    };
    struct Course {
        Surface surface;
        int descriptor=0;
        bool missing=false;
    };
    std::vector<Region> regions;
    mutable std::set<std::array<int,2>> removed_upper;
    void remove_upper(const CollisionData&,int region,int shape,Point p,int half_x,int half_z) const;
    std::array<std::array<std::uint8_t,48>,114> lanes{};
    std::array<std::array<std::uint8_t,4>,114> junctions{};
    static RoadMap load(const std::filesystem::path&);
    int camera_region(Point eye) const;
    Surface surface(int region,Point p) const;
    int lane(Surface surface,Point p,int candidate) const;
    static int target_direction(Point destination, Point position);
    Course course(int region,Point position,int desired,int heading) const;
    static int exit_heading(int descriptor);
    Point advance(int region,Point position,int descriptor,int slope) const;
};
}

namespace woj::mission {
struct SteeringTables;
struct RoadTraffic;
// Current MAING road command, after the MoveCarFast and Patrol wrappers.
enum class RoadOrder { move, attack, patrol, fast, catch_up };
struct RoadDriver {
    static constexpr int lost_lane=20;
    using Point=RoadMap::Point;
    bool active=false,unhandled=false,ambient=false,flying=false;
    int region=0,heading=0,yaw=0,action=1,remaining=0,cruise=0,speed=0,interval=0;
    int previous_clock=0,next_clock=0,clearance=0,following=-1,bucket_clock=0;
    Point bucket_position{};
    int signal=0,signal_direction=5;
    bool approaching=false,admitted=false;
    Point position{},fraction{},velocity{},endpoint{};
    bool begin(const RoadMap&,int region,Point spawn,int angle,int profile_speed,int ride_height,int now);
    bool plan(const SteeringTables&,int region,Point target,int target_speed,
              RoadOrder order=RoadOrder::move,const RoadTraffic* traffic=nullptr);
    bool sample(const SteeringTables&,Point& next);
    void advance_clock(int now);
};
}
