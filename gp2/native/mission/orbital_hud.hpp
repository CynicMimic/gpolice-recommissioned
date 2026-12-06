#pragma once
#include "steering.hpp"
#include "vehicle.hpp"
#include <algorithm>
#include <array>
#include <vector>
#include <string_view>
namespace woj::mission {
// GP3DSP800c5160: only cockpit view2 submits reticle primitives.
inline bool orbital_reticle_visible(int view_mode) {return view_mode==2;}
inline int orbital_target_depth(int actor_class) {return actor_class==5?300000:800000;}
inline std::string_view orbital_target_name(int actor_class,std::string_view profile_name) {
    return actor_class==5?"TURRET":actor_class==6?"BUILDING":profile_name;
}


struct OrbitalSprite {int material,x,y,width,height,u=0,v=0,flags=1;};
struct OrbitalCorner {int x,y,u,v;};
inline std::array<OrbitalCorner,4> orbital_quad(const OrbitalSprite& s) {
    // Source images3862/3864 are uploaded sideways (image flag4).
    if(s.material==3862 || s.material==3864)return {{{s.x+s.width,s.y,s.v,s.u+s.width},
        {s.x+s.width,s.y+s.height,s.v+s.height,s.u+s.width},
        {s.x,s.y,s.v,s.u},{s.x,s.y+s.height,s.v+s.height,s.u}}};
    const int u0=s.u+((s.flags&2)?s.width:0),u1=s.u+((s.flags&2)?0:s.width);
    const int v0=s.v+((s.flags&4)?s.height:0),v1=s.v+((s.flags&4)?0:s.height);
    return {{{s.x,s.y,u0,v0},{s.x+s.width,s.y,u1,v0},
             {s.x,s.y+s.height,u0,v1},{s.x+s.width,s.y+s.height,u1,v1}}};
}
// GP3DSP 800c3818. Width/height are GPU coordinate extents, not texel counts.
inline std::vector<OrbitalSprite> orbital_panels(int speed,int hull) {
    std::vector<OrbitalSprite> out{{3855,461,85,63,63},{3857,438,148,63,63},
        {3855,-7,85,63,63,0,0,3},{3857,16,148,63,63,0,0,3},
        {3859,318,11,63,31},{3858,255,11,63,31},
        {3859,131,11,63,31,0,0,3},{3858,193,11,63,31,0,0,3}};
    if(speed>=0) {
        if(speed<9500) {const int h=speed*40/9500;if(h)out.push_back({3864,26,166-h,31,h,0,40-h});}
        else {out.push_back({3864,26,126,31,63});const int h=(speed-9500)*32/9500;
              if(h)out.push_back({3863,26,126-h,31,h-1,0,32-h});}
    }
    hull=std::max(0,hull);
    if(hull<=50){const int h=hull*39/50;out.push_back({3862,469,165-h,31,h,0,39-h});}
    else {const int h=(hull-50)*31/50;out.push_back({3861,472,126-h,31,h-1,0,32-h});out.push_back({3862,469,126,31,63});}
    return out;
}
inline std::array<OrbitalSprite,2> orbital_radar_panels() {return {{{3854,423,47,63,63},{3854,31,47,63,63,0,0,3}}};}
inline std::array<OrbitalSprite,4> orbital_reticle(int x=256,int y=128) {
    return {{{3860,x-23,y,31,31},{3860,x-9,y,31,31,0,0,3},
             {3860,x-23,y-32,31,31,0,0,5},{3860,x-9,y-32,31,31,0,0,7}}};
}
struct OrbitalAimLine {int x0,y0,x1,y1;std::array<int,3> colour;};
inline std::array<OrbitalAimLine,4> orbital_aim_lines(int x,int y,int secondary) {
    const bool guided=secondary>=0 && secondary<=5 && secondary!=1;
    const std::array<int,3> colour=guided?std::array<int,3>{50,255,50}:std::array<int,3>{255,50,0};
    return {{{x-4,y,x-8,y,colour},{x+4,y,x+8,y,colour},
             {x,y-4,x,y-8,colour},{x,y+4,x,y+8,colour}}};
}
struct OrbitalContact {int x,y;std::array<int,3> colour;};
inline OrbitalContact orbital_contact(const SteeringTables& t,const steering::Matrix& basis,
                                      steering::Vector delta,int side,int aspect=11874) {
    steering::Vector local{};
    // 80021658 rounds each product separately before adding, not the final dot.
    for(int row=0;row<3;++row)for(int k=0;k<3;++k)local[row]+=(std::int64_t(delta[k])*basis[row*3+k])>>14;
    auto direction=steering::normalized(t,local);for(int& v:direction)v=v*23/16384;
    constexpr std::array<std::array<int,3>,4> colours{{{50,50,255},{0,255,0},{255,0,0},{64,255,255}}};
    return {direction[0]+(direction[2]>0?66:450),65-((direction[1]*aspect)>>14),colours[std::clamp(side,0,3)]};
}
inline std::array<int,4> orbital_weapon_slots(const PlayerInventory& inv) {
    std::array<int,4> slots{};slots.fill(-1);slots[0]=inv.secondary;
    if(slots[0]<0)return slots;
    for(int i=1;i<4;++i) {
        int next=slots[i-1];
        do {next=(next+1)%7;if(next==slots[0])break;} while(next==0 || (inv.slots[next]<=0 && (next!=5 || inv.slots[next]<0)));
        slots[i]=next;
    }
    if(slots[1]==slots[0] && inv.slots[slots[1]]<1)for(int i=1;i<4;++i)slots[i]=-1;
    return slots;
}
struct OrbitalWeaponRow {int slot,y,red,green,blue;};
inline std::vector<OrbitalWeaponRow> orbital_weapon_rows(const PlayerInventory& inventory,int previous,int age) {
    const bool sliding=previous>=0 && age>=0 && age<=200;
    auto preview=inventory;if(sliding)preview.secondary=previous;
    const auto slots=orbital_weapon_slots(preview);
    if(!sliding)return {{slots[0],185,255,0,0},{slots[1],193,90,0,0},{slots[2],201,45,0,0}};
    const int step=age/25;
    return {{slots[0],187-step,0,255-step*255/8,0},{slots[1],195-step,0,90+step*165/8,0},
            {slots[2],203-step,0,45+step*45/8,0},{slots[3],211-step,0,step*45/8,0}};
}

}
