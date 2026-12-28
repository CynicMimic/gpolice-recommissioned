#pragma once

#include "steering_road.hpp"
#include <map>
#include <optional>
#include <vector>

namespace woj::mission {
struct RoadPeer {
    using Point=RoadMap::Point;
    int id=-1,speed=0,following=-1;
    Point position{},velocity{},bucket_position{},forward{};
    int bucket_clock=0;
};

struct StreetSignals {
    struct Signal {
        std::array<int,2> cell{};
        int height=0,phase=0;
        std::array<int,4> total{},scripted{};
    };
    std::map<int,Signal> active;
    int serial=0;
    static std::array<int,2> cell(const RoadMap&,int region,RoadMap::Point);
    void acquire(const RoadMap&,RoadDriver&,RoadMap::Point,bool approaching);
    void release(RoadDriver&);
    void approach(const RoadMap&,RoadDriver&);
    bool enter(const RoadMap&,RoadDriver&);
};
struct RoadTraffic {
    using Point=RoadMap::Point;
    StreetSignals* signals=nullptr;
    int self=-1;
    std::vector<RoadPeer> peers; // bucket list order, newest first within a cell
    struct Gate { Point center,half; int heading; bool open; int destination=-1; };
    std::vector<Gate> gates; // Original linked-list order.
    // With no destination MAING requests a fresh cardinal direction
    // from the scene stream for each lane and lookahead decision.
    unsigned* idle_seed=nullptr;
    int direction(Point target,Point position) const;
    bool civilian_gate_pass(const RoadDriver&) const;
    const Gate* approaching_gate(const RoadDriver&) const;
    // No matching gate means a turn. A gate ahead keeps the current region.
    std::optional<int> gate_region(const RoadDriver&) const;
    const RoadPeer* nearby_target(Point position,int rings=3) const;
    const RoadPeer* candidate(const SteeringTables&,Point from,Point to,int heading,int curve) const;
    const RoadPeer* ahead(const SteeringTables&,const RoadDriver&,Point target) const;
    int overtake(const SteeringTables&,RoadDriver&,int request) const;
    static int yield_speed(int previous,const RoadPeer&,Point from);
};
}
