#pragma once
#include "steering.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
namespace woj::mission {
struct CraftLight {
    int radius=0;
    std::array<int,3> colour{};
    bool operator==(const CraftLight& other) const {return radius==other.radius && colour==other.colour;}
};
// MAING800719dc–80071ccc: first engine special selects colour; all engine
// special strengths contribute to the radius. This is independent of guns.
inline CraftLight craft_light(const std::array<unsigned,4>& specials) {
    int first=-1,total=0;
    for(int i=0;i<4;++i)if((specials[i]&31)==1) {
        if(first<0)first=i;
        total+=std::int16_t(specials[i]>>16);
    }
    if(first<0)return {};
    CraftLight result{std::clamp(total*65000/1024,32500,65000),{180,180,180}};
    switch((specials[first]>>5)&2047) {
    case 4:result.colour={251,91,0};break;
    case 8:result.colour={117,107,229};break;
    case 10:result.colour={139,75,187};break;
    case 20:result.colour={85,16,0};break;
    case 0:result.colour={128,0,0};break;
    case 3:result.colour={0,128,0};break;
    case 1:result.colour={0,0,128};break;
    case 23:result.colour={139,0,0};break;
    case 21:result.colour={0,0,139};break;
    case 9:result.colour={251,112,53};break;
    }
    return result;
}
struct LocalLight {
    int strength=0;
    std::array<int,3> direction{},colour{};
    bool operator==(const LocalLight& other) const {
        return strength==other.strength && direction==other.direction && colour==other.colour;
    }
};
// GP3DGR800fbf18 is deliberately different from the AI distance helper.
inline int light_distance(steering::Vector delta) {
    const int x=std::abs(delta[0]),y=std::abs(delta[1]),z=std::abs(delta[2]);
    const int xy=std::max(x,y)+(std::min(x,y)>>1);
    return std::max(xy,z)+(std::min(xy,z)>>1);
}
inline LocalLight local_light(steering::Vector delta,const CraftLight& light,bool orbital=false,bool pavement=false) {
    if(light.radius<=0)return {};
    const int distance=light_distance(delta),range=pavement?light.radius:2*light.radius;
    // GP3DSP800d6c58 uses quarter-distance for attenuation, while its
    // direction normalization still uses the full light-distance value.
    const int attenuation=orbital?distance>>2:distance;
    if(attenuation>=range)return {};
    LocalLight result{std::min(255,(range-attenuation)*256/range),{},light.colour};
    if(pavement){result.direction[1]=16*(result.strength+1);return result;}
    for(int i=0;i<3;++i) {
        const int normal=distance ? int(-std::int64_t(delta[i])*16384/distance) : i==0 ? 0 : -11585;
        result.direction[i]=(-normal*(result.strength+1))>>10;
    }
    return result;
}
// Original800ee920 retains two slots without sorting; with camera fill,
// 800f1334 consumes the first slot. Equal strengths retain the earlier entry.
inline void select_local_light(std::array<LocalLight,2>& slots,const LocalLight& next) {
    const int least=slots[1].strength<slots[0].strength ? 1 : 0;
    if(next.strength>slots[least].strength)slots[least]=next;
}
// GP3DGR 800fd36c submits compact pavement with upright Q12 normal and
// neutral texture modulation. Full lit polygons share its GTE colour arithmetic.
inline int urban_shade(int ambient,int sunlight,int lambert,int fill,int local_sum) {
    const int light=(ambient<<4)+((sunlight*16*lambert+255*16*fill+local_sum)>>12);
    return std::clamp((127*light)>>12,0,255);
}

struct ModelFill {
    int strength;
    std::array<int,3> normal;
    std::array<int,3> direction() const {
        std::array<int,3> result{};
        for(int i=0;i<3;++i)result[i]=(-normal[i]*(strength+1))>>10;
        return result;
    }
};
// GP3DGR 800ee048: model-only white fill, rotating with camera heading.
// 800e5450 converts this Q14 vector/intensity to the GTE Q12 light row.
inline ModelFill model_fill(const SteeringTables& tables,int original_heading,int height) {
    const int strength=std::clamp(int((std::int64_t(height)+253952)*255/720896)+64,32,255);
    const int angle=-original_heading;
    return {strength,{(11585*tables.sine(angle))>>14,-11585,(11585*tables.cosine(angle))>>14}};
}
}
