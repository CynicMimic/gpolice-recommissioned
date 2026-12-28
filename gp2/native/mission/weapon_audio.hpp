#pragma once
#include "flight.hpp"
namespace woj::mission {
struct WeaponSound { int resource=0,volume=0,pitch=256; };
// Original 80015d88 arguments use volume bytes and pitch256 as unity.
inline WeaponSound npc_launch_sound(FlightWeapon weapon,unsigned projectile_class,bool turret,bool special_cannon=false) {
    if(weapon==FlightWeapon::epp)return {1221,170,256};
    if(weapon==FlightWeapon::cannon && special_cannon)return {1212,130,356};
    if(weapon==FlightWeapon::laser)return {1234,150,256};
    if(weapon==FlightWeapon::cannon && turret)return {1234,220,256};
    if(weapon==FlightWeapon::cannon)return projectile_class==0x10000?WeaponSound{1236,220,266}:WeaponSound{1236,130,246};
    return {};
}
inline WeaponSound primary_weapon_sound(PlayerVehicle vehicle,int primary) {
    if(vehicle==PlayerVehicle::raptor)return {1249,50,256};
    if(vehicle==PlayerVehicle::rhino)return primary==0?WeaponSound{1268,200,356}:WeaponSound{};
    if(vehicle==PlayerVehicle::corsair)return {};
    if(vehicle==PlayerVehicle::venom && (primary==5 || primary==6))return {};
    return {1261,160,256};
}
inline std::vector<WeaponSound> launch_weapon_sounds(PlayerVehicle vehicle,const WeaponRequest& request,bool begin_burst) {
    const int type=request.type;
    switch(request.effect) {
    case WeaponEffect::bullet:
        if(vehicle==PlayerVehicle::corsair)return {{1254,170,384}};
        return {};
    case WeaponEffect::laser:
        // Player-owned type16 emits both original discharge layers.
        if(type==16)return {{1234,150,316},{1233,150,306}};
        return {{1234,150,256}};
    case WeaponEffect::epp:
        if(vehicle==PlayerVehicle::corsair)return {{1221,170,256},{1221,200,256}};
        return {{1221,170,256}};
    case WeaponEffect::bomb:
        if(type==4)return {};
        if(type==6)return {{1224,255,216}};
        return {{1252,type==2?150:type==3?120:100,256}};
    case WeaponEffect::missile:
        if(vehicle==PlayerVehicle::raptor) {
            if(type==14)return {{1245,200,256}};
            if(type==12 || type==15)return {{1248,150,256}};
            if(type==6 && request.salvo_index==6)return {{1248,200,256}};
        } else if(vehicle==PlayerVehicle::corsair) {
            if(type==19 && begin_burst)return {{1256,200,256}};
        } else if(vehicle==PlayerVehicle::rhino) {
            if(type==18)return {{1233,80,280}}; // GAME.BIN 80124374, mortar
        } else {
            if(type==1 || type==11)return {{1263,80,280}};
            if(type==9 || type==10)return {{1264,150,256}};
        }
        return {};
    default:return {};
    }
}
inline std::vector<WeaponSound> contact_weapon_sounds(const FlightImpact& hit,bool player,unsigned next_random) {
    if(hit.expired || hit.pulse)return {};
    const bool actor=hit.actor_id>=0;
    switch(hit.weapon) {
    case FlightWeapon::cannon: {
        if(!actor && player && hit.type==11)return {};
        std::vector<WeaponSound> sounds{{actor?1213:1212,140,256}};
        if((actor?next_random:next_random>>5)%5==0)sounds.push_back({1231,140,256});
        return sounds;
    }
    case FlightWeapon::missile:case FlightWeapon::seeker:
        if(actor && hit.type==17 && hit.age_clock<200)return {};
        return {{1224,255,216}};
    case FlightWeapon::bomb:
        if(hit.type==3 || hit.type==4 || hit.type==5 || hit.type==7)return {};
        if(hit.type==2 || hit.type==8)return {{1224,255,236}};
        if(hit.type==6)return {{1224,245,235}};
        return {{1224,225,256}};
    case FlightWeapon::laser:return {{actor?1226:1225,200,256}};
    case FlightWeapon::epp:
        if(!actor && hit.type==0)return {{1225,255,256}};
        return {};
    }
    return {};
}
}
