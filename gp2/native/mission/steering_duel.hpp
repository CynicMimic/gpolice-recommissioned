#pragma once

#include "steering.hpp"

namespace woj::mission::steering {
// MAING's 8007be74, 8007bfd0, 8007cae0 and 8007ce94 share these pilot fields.
struct DuelPilot {
    int role=0, skill=0, state=0, deadline=0, hull=0, prior_hull=0;
    int cruise=0, maximum=0, period=1, command=0;
    Vector position{}, velocity{}, destination{};
    Matrix orientation{};
};
struct DuelDecision {
    enum class Route { none, target, terrain_clamped };
    Route route=Route::none;
    Vector point{};
    bool requests_gun=false;
};
DuelDecision duel(const SteeringTables&,DuelPilot& self,DuelPilot& target,
                  bool targets_each_other,int clock,int lead,unsigned& seed);
struct EscortTarget {
    bool waypoint=false, active=true, team_formation=false, space=false;
    int role=0, placement_class=0, radius=0;
    Vector position{};
};
struct EscortDecision {
    bool move=false;
    int speed=0;
    Vector point{};
};
EscortDecision escort(const SteeringTables&,int& state,Vector& offset,int& slot,unsigned& seed,
                      Vector position,int maximum,const EscortTarget&);

struct Guns {
    unsigned profile=0;
    std::array<unsigned,10> mounts{};
    int role=0, skill=0, next_mount=0, ready_at=0;
    int secondary_ready_at=0; // +388 shared with EPP, independent of gun readiness at +384.
    int target_refresh=-1; // +392, last transport gun roster update.
    int missiles=0;
    bool forward_contact=false;
};
// 80071274 and 8007eacc. Only the guided secondary selectors use this magazine.
inline int guided_type(unsigned profile) {
    const unsigned selector=(profile>>4)&15;
    return selector==5?1:selector==6?11:0;
}
bool guided_lock(const SteeringTables&,const Guns&,const DuelPilot&,Vector target,int now);
struct GunRequest {
    int slot, skill, vertical_error;
    unsigned descriptor;
    bool aimed;
};
struct GunRound { Vector origin{}, direction{}; }; // raw position and Q14 nose
GunRound muzzle_round(const SteeringTables&,const SteeringTables::Mount&,const GunRequest&,Vector body,
                      Vector fraction,const Matrix& orientation,Vector target,unsigned& seed);
using GunEmitter=std::function<bool(const GunRequest&)>;
struct Infantry;
unsigned road_fire(const SteeringTables&,Guns&,Vector position,const Matrix&,Vector target,int now,
                   unsigned spent,unsigned& seed,const std::function<bool()>& clear,const GunEmitter&,
                   Infantry* infantry=nullptr,int* heading=nullptr,int* speed=nullptr);
unsigned fire_guns(const SteeringTables&, Guns&, Vector position,const Matrix&,Vector target,int now,
                   unsigned spent,const std::function<unsigned&()>& start_check,
                   const std::function<bool()>& clear,const GunEmitter&);

}
