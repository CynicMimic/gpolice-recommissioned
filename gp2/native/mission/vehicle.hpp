#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace woj::mission {

struct SteeringTables;

// GP3DSP digital Corsair controller. The matrix rows are right, up and nose.
// Velocity is in the original transform's fixed-point units per game clock.
struct CorsairMotion {
    using Vector = std::array<int,3>;
    using Matrix = std::array<std::int16_t,9>;
    Matrix basis{16384,0,0,0,16384,0,0,0,16384};
    Vector velocity{}, local{}, rates{}, ramp{}, pressed{};
    int forward_accel=0, mode=0, drive_start=0, drive_release=-1000;
    int previous_pad=0, clock=0, normalizations=0;
    bool started=false;
    void update(const SteeringTables&, unsigned pad, int elapsed, const Vector& relative_motion = {});
    // The first game's direct mouse and stick look (docs/CONTROLS.md): turn
    // about the craft's up axis and pitch about its right axis, in 65536-a-turn
    // units, positive right and nose up. Leaves rates and velocity alone.
    void look(const SteeringTables&, int yaw, int pitch);
};

using WeaponBasis=CorsairMotion::Matrix;
WeaponBasis launch_basis(const SteeringTables&,WeaponBasis,int yaw,int pitch);
void steer_projectile(const SteeringTables&,WeaponBasis&,CorsairMotion::Vector target_delta,
                      int turn_limit,int spread);

enum class PlayerVehicle { havoc, venom, rhino, raptor, corsair };

PlayerVehicle player_vehicle(int model);
int player_max_hull(PlayerVehicle vehicle, int difficulty=1);
// MAING8006e170 doubles player-owned non-EPP projectile contact damage on Easy.
int player_weapon_damage(int amount,bool epp,int difficulty=1);

struct PlayerInventory {
    PlayerVehicle vehicle = PlayerVehicle::havoc;
    std::array<int,15> slots{}, capacity{};
    unsigned count = 15;
    int primary = 0, secondary = -1;
    bool cycle_requested=false;
    // GPed exposes both lasers as authored weapon choices.
    bool custom_gyro=false;

    void configure(int model);
    void update_support(bool escort,bool ground_team);
    void select_secondary(bool cycle=false);
    void resolve_secondary();
    void next_preview();
    // The first game's Weapon_Select_Down: the previous loaded secondary, the
    // reverse of select_secondary(true). Not part of the PAL controls.
    void select_previous_secondary();
    int secondary_amount() const {return secondary<=0 ? 0 : slots[secondary];}
    void rearm(const std::vector<int>& signed_bytes, bool docking=false);
};

} // namespace woj::mission
