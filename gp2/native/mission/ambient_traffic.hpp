#pragma once

#include "steering.hpp"
#include <array>
#include <filesystem>
#include <vector>

namespace woj::mission {
struct AmbientTraffic {
    using Point=RoadMap::Point;
    struct Profile {
        int model=0,cft=0,cruise=0,clearance=0,hull=0;
        Point half{};
        int contact=0;
    };
    struct Slot {
        RoadDriver road;
        Point destination{};
        int model=0,row=0,wake=0,hull=0;
        bool flying=false;
        int last_player_contact=-1,player_contact_due=-1;
        Point player_contact_velocity{};
        std::uint64_t schedule_order=0;
    };
    struct View {
        Point eye{},nose{};
        bool active=true,alternate=false;
        int cone=0x2d41; // Q14 cosine: the original 45-degree exclusion cone ahead
        // [Camera] ExtendCivilianRange (docs/VIEW-DEPTH.md#civilian-range): the
        // cone applies within `suppress`; candidates come from a grid `radius`
        // 16384-unit tiles each way, walked through `order` (2*radius+1
        // entries). The PAL values are 100000, 8 and the disc's tile_order.
        int suppress=100000,radius=8;
        const std::vector<unsigned char>* order=nullptr;
    };
    std::array<Profile,17> profiles{};
    std::array<unsigned char,17> tile_order{};
    std::vector<unsigned char> density;
    std::array<int,2> capacity{},population{};
    std::vector<Slot> slots;

    static constexpr int first_id=32768;
    static AmbientTraffic load(const std::filesystem::path&);
    void start(unsigned& seed,int now);
    int limit(int region,bool flying,bool recycle) const;
    bool find(const SteeringTables&,int region,View,const std::vector<Point>& occupied,unsigned& seed,Point& output) const;
    bool cell(const RoadMap&,int region,Point,const std::vector<Point>& occupied,unsigned& seed,Point& output) const;
    void place(Slot&,const RoadMap&,int region,Point,int now,unsigned& seed) const;
    static int reschedule(int time,unsigned& seed);
    // A fixed permutation of 0..width-1 for search grids wider than the PAL's 17.
    static std::vector<unsigned char> tile_order_for(int width);
};
}
