#pragma once
#include "steering.hpp"
#include <array>
namespace woj::mission {
// MAING800b4a2c: collision half-extents, callback period, low flags and hull.
struct PlacedTurretRow {steering::Vector half;int period;unsigned flags;int hull;};
inline constexpr std::array<PlacedTurretRow,21> placed_turret_rows{{
 {{2000,2300,2000},200,0x832,2000},{{2000,2300,2000},200,0x52,1000},
 {{1500,1500,1500},800,0x101,200},{{1500,1500,1500},800,0x181,200},
 {{0,0,0},400,0x232,1000},{{0,0,0},100,0x652,1000},
 {{2000,2300,2000},250,0x32,1000},{{2000,2300,2000},100,0x452,1000},
 {{0,0,0},750,0xa32,1000},{{0,0,0},250,0x2232,1000},
 {{0,0,0},200,0x3a11,1000},{{2000,2300,2000},200,0x112,1000},
 {{2000,2300,2000},200,0x52,1000},{{2000,2300,2000},200,0x832,2000},
 {{2000,2300,2000},100,0x452,1000},{{2000,2300,2000},150,0x431,4000},
 {{0,0,0},250,0x2232,1000},{{0,0,0},250,0x8a22,0},
 {{2000,2300,2000},200,0x842,1000},{{2000,2300,2000},200,0x901,2500},
 {{1500,1500,1500},800,0x981,200}
}};
inline int placed_turret_row(int type) {
 if(type<0)return -1;
 if(type<16)return type;
 if(type<32)return type-16;
 if(type==51)return 18;
 if(type==52||type==68)return 19;
 if(type==53||type==69)return 20;
 return type<51?type-32:-1;
}
inline int placed_turret_base(unsigned random) {return random%4<2?3930:0;}
struct PlacedTurretTarget {int id,side;steering::Vector position;};
inline int placed_turret_target(const SteeringTables& tables,int row,int raw,unsigned mask,
    steering::Vector origin,int heading,bool orbital,int player,const std::vector<PlacedTurretTarget>& targets) {
    if((placed_turret_rows.at(row).flags&0x2200)==0x200)return -1;
    const bool player_only=(raw>=16 && raw<32) || raw==68 || raw==69;
    int nearest=-1,distance=120000;
    for(const auto& target:targets) {
        if(player_only?target.id!=player:target.side<0 || target.side>3 || !(mask&(1u<<target.side)))continue;
        const int dx=target.position[0]-origin[0],dy=target.position[1]-origin[1],dz=target.position[2]-origin[2];
        const int d=row==19?(std::abs(dx)+std::abs(dy)+std::abs(dz))/2:
            row==2 && orbital?(std::abs(dx)+std::abs(dy)+std::abs(dz))/6:
            std::abs(dx)+std::abs(dy/4)+std::abs(dz);
        if(d>=distance)continue;
        if(row==15 && std::abs(int(std::int16_t(16384-tables.polar(dx,dz).angle))-heading)>16383)continue;
        nearest=target.id;distance=d;
    }
    return nearest;
}
}
