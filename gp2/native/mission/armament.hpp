#pragma once

#include "vehicle.hpp"

#include <array>
#include <filesystem>
#include <map>
#include <vector>

namespace woj::mission {

enum class WeaponEffect { bullet,laser,missile,bomb,epp,wingman,ground_team };
enum class Muzzle { cannon, right, left, payload, extra };
struct WeaponRequest {
    WeaponEffect effect;
    Muzzle muzzle;
    int type, salvo_index=1, pitch=0, yaw=0, side_impulse=0, up_impulse=0;
    int target=-1;
    bool primary=false;
    int burst_member=1; // Corsair type19 colour slot; the source launch packet keeps salvo_index=1
};

struct MissileProfile {
    int flags=0, turn_rate=0, turn_limit=0, urban_life=0,space_life=0;
    int launch_speed=0,period=0,ignition=0,damage=0,cruise=0;
};

struct WeaponAssets {
    std::array<std::array<int,3>,5> muzzles{};
    std::map<int,MissileProfile> missiles;
    static WeaponAssets load(const std::filesystem::path&);
};

struct Armament {
    // Event times use the original PAL movement clock, including shared cooldowns.
    int clock=20000,primary_last=0,primary_refill=0,epp_refill=0,secondary_last=0;
    int bomb_last=0,epp_last=0,laser_last=0,command_last=0,cycle_last=0,queued_cycles=0;
    int previous_secondary=-1;
    // +1 next, -1 previous (the first game's Weapon_Select_Down, docs/CONTROLS.md).
    int queued_direction=1;
    bool held_previous=false;
    int recoil=0,primary_lockout=0,rail=0,burst=0,burst_slot=-1,cluster=0,cluster_last=0;
    int lock_last=0,lock_count=0,burst_completed=0;
    std::array<int,8> locked{{-1,-1,-1,-1,-1,-1,-1,-1}},locked_at{};
    bool held_secondary=false,held_cycle=false,scatter_alternate=false;
    std::vector<WeaponRequest> requests;
    void rearm(PlayerInventory&,const std::vector<int>& row,bool docking,bool opening);
    void update(PlayerInventory&,int elapsed,bool primary,bool secondary,bool cycle,int target,int classification=1,
                bool previous=false);
private:
    void fire_primary(PlayerInventory&);
    void fire_secondary(PlayerInventory&,int slot,int target);
    void salvo(PlayerInventory&,int target);
    void shot(WeaponEffect,Muzzle,int type,int index=1,int pitch=0,int yaw=0);
    Muzzle next_rail();
};

}
