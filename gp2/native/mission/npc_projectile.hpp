#pragma once
#include "flight.hpp"
namespace woj::mission {
struct NpcProjectileSpec {
    FlightWeapon weapon=FlightWeapon::cannon;
    int type=0,speed=40000,lifetime=1000,damage=63,half=500,half_y=-1,wall_half=300,phase=0;
};
// Gun dispatch sets the swept-world registration flag from X/Z range and
// region at launch. Actor collision has its own registration.
inline bool npc_world_contact(FlightWeapon weapon,steering::Vector origin,steering::Vector eye,
                              int region,int observer_region) {
    // 8007f9b8 always registers the EPP's wall sweep in its launch region.
    if(weapon==FlightWeapon::epp)return true;
    const int range=weapon==FlightWeapon::missile?100000:200000;
    return region==observer_region && std::abs(std::int64_t(origin[0])-eye[0])<=range &&
           std::abs(std::int64_t(origin[2])-eye[2])<=range;
}
// 800212e0 passes the low 32 bits of the squared magnitude to the original root.
inline int npc_missile_speed(const SteeringTables& tables,steering::Vector inherited,int launch) {
    unsigned squared=0;
    for(auto component:inherited)squared+=unsigned(component)*unsigned(component);
    return launch+int(tables.root(squared));
}
// MAING8006d830 dispatches gun descriptors, distinct from missile type IDs.
// Constructor800b0fd8 remaps orbital NPC cannons;8006dbac maps14/15 to5/10.
inline NpcProjectileSpec npc_projectile_spec(int descriptor,bool space,const WeaponAssets& assets,unsigned cannon_flags=3) {
    NpcProjectileSpec s;
    if(descriptor>=1 && descriptor<=9) {
        static constexpr int orbital[]={0,21,23,23,22,21,23,7,21,21};
        s.type=space?orbital[descriptor]:descriptor;
        //800b0fb8/800b15dc: packet flag8 is the special cannon variant,
        //not a subtype. The orbital standalone row2 uses flags11.
        if(cannon_flags&8) {s.speed*=2;s.lifetime=1250;s.damage=400;}
    } else if(descriptor==10 || descriptor==12 || descriptor==16 || descriptor==24) {
        s.weapon=FlightWeapon::laser;s.type=descriptor;s.speed=70000;s.lifetime=700;
        s.damage=200;s.half=250;s.half_y=200;s.wall_half=100;
    } else if(descriptor==14 || descriptor==15) {
        s.weapon=FlightWeapon::missile;s.type=descriptor==14?5:10;
        const auto p=assets.missiles.find(s.type);if(p==assets.missiles.end()){s.type=0;return s;}
        s.speed=p->second.launch_speed;s.lifetime=(space?p->second.space_life:p->second.urban_life)/2;
        s.damage=p->second.damage;s.half=s.type==10?1400:700;s.wall_half=100;s.phase=3;
    }
    return s;
}
}
