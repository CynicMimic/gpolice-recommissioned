#pragma once
#include "steering.hpp"

namespace woj::mission {
struct AsteroidPlayer {
    steering::Vector position{},velocity{},drift{};
    steering::Matrix matrix{16384,0,0,0,16384,0,0,0,16384};
    steering::View view;
    steering::Matrix view_basis{};
    // Sector side planes: Q14 (-sin, cos) of the horizontal half-angle. The
    // default is the original 4:3 view; GameplayView = auto widens it.
    int sector_a=-8473,sector_b=14067;
    const CollisionData* world=nullptr;
    bool accelerating=false;
};
struct Asteroid {
    int id=0,model=0,kind=0,scale=256,half=0,health=1000,next=0,last_contact=-1;
    steering::Vector position{},fraction{},velocity{},angle{},spin{};
    steering::Matrix basis{};
    unsigned short tint=0;
    int sector=INT32_MAX,angle_clock=0,position_clock=0;
    bool fragment=false,visible=false;
};
class Asteroids {
    int serial_=0,tint_=0,requested_=0,clock_=0;
    Asteroid make(const SteeringTables&,const AsteroidPlayer&,unsigned&,int now,int ordinal,
                  bool directional,const Asteroid* parent);
public:
    static constexpr int first_id=65536;
    static unsigned short scripted_tint(unsigned index);
    std::vector<Asteroid> actors;
    // Original flags17: caller owns the preceding count draw and effects.
    int spawn_scripted(const SteeringTables&,const AsteroidPlayer&,unsigned& seed,int count,int clock,
                       steering::Vector position,unsigned short tint,int scale);
    void command(const SteeringTables&,const AsteroidPlayer&,unsigned&,int count);
    void step(const SteeringTables&,const AsteroidPlayer&,unsigned&,int clock);
    // True when a player hit destroyed a full asteroid (kill counter 1).
    bool damage(const SteeringTables&,const AsteroidPlayer&,unsigned&,int id,int amount);
    void touch(const SteeringTables&,AsteroidPlayer&,int id,int contact_clock=-1);
    static bool in_view(const AsteroidPlayer&,const Asteroid&,int base_scale);
    const std::map<int,std::uint16_t>* model_scales=nullptr;
    static steering::Vector reposition(const SteeringTables&,const AsteroidPlayer&,unsigned&);
};
}
