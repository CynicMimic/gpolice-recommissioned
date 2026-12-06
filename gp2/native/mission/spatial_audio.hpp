#pragma once
#include "steering.hpp"
#include <algorithm>
#include <cstdlib>

namespace woj::mission {

struct StereoLevel {
    int left=0, right=0; // SPU amplitude, 0..16320 at full game volume
};

// PAL stereo driver 32a38 reads opposite ends of its 31-entry curve.
inline StereoLevel stereo_channels(int volume,int pan) {
    constexpr int curve[]={255,255,255,255,255,255,255,255,243,243,230,230,218,218,205,179,
                           167,155,143,131,119,107,95,83,71,60,48,35,23,12,0};
    const int gain=volume*64;
    return {(gain*curve[pan])>>8,(gain*curve[30-pan])>>8};
}

inline int sound_pan(const SteeringTables& tables,steering::Vector delta,steering::Vector right) {
    const auto direction=steering::normalized(tables,delta);
    int dot=0;
    for(int i=0;i<3;++i)dot+=right[i]*direction[i];
    return std::clamp(16+(dot>>14)/512,0,30);
}

inline StereoLevel panned_level(const SteeringTables& tables,int volume,
                                steering::Vector delta,steering::Vector right) {
    return stereo_channels(volume,sound_pan(tables,delta,right));
}

// PAL 80015d88 applies the full Manhattan distance to a positional one-shot.
inline StereoLevel spatial_level(const SteeringTables& tables,int volume,
                                 steering::Vector source,steering::Vector eye,steering::Vector right) {
    steering::Vector delta{};
    std::int64_t distance=0;
    for(int i=0;i<3;++i) {
        const auto d=std::int64_t(source[i])-eye[i];
        distance+=std::abs(d);
        if(distance>=240000)return {};
        delta[i]=int(d);
    }
    return panned_level(tables,int((240000-distance)*volume/240000),delta,right);
}

enum class EngineEmitter { traffic, ground, aircraft };

inline int engine_volume(EngineEmitter emitter,bool heavy,bool disabled,steering::Vector delta) {
    const int limit=emitter==EngineEmitter::traffic ? 20000 : emitter==EngineEmitter::ground ? 32000 : 120000;
    const auto distance=std::abs(std::int64_t(delta[0]))+std::abs(delta[1]/4)+std::abs(std::int64_t(delta[2]));
    if(distance>=limit)return -1;
    const int peak=emitter==EngineEmitter::aircraft ? (heavy ? 255 : 200) : (heavy ? 150 : 100);
    const int volume=peak-int(distance*peak/limit);
    return disabled ? volume/2 : volume;
}

// PAL 80016224 quantizes both velocities before subtraction. The signed dot
// and squared magnitude use the low 32 bits of the original MIPS products.
inline int engine_pitch(int pitch,steering::Vector delta,steering::Vector velocity,steering::Vector listener_velocity) {
    std::uint32_t dot=0,energy=0;
    for(int i=0;i<3;++i) {
        const int v=(velocity[i]>>8)-(listener_velocity[i]>>8);
        dot-=std::uint32_t(v)*std::uint32_t(delta[i]);
        const auto square=std::int32_t(std::uint32_t(v)*std::uint32_t(v));
        energy+=i==1 ? square/4 : square;
    }
    const int change=44*std::clamp(std::int32_t(energy),-1400,1400)/1400;
    return pitch+(std::int32_t(dot)>0 ? change : std::int32_t(dot)<0 ? -change : 0);
}

inline int engine_resource(int index) {
    // MAING's 14 CFT sound handles at 800b2d08.
    constexpr int resources[]={1219,1219,1219,1238,1219,1219,1227,1219,1220,1220,1220,1220,1220,1220};
    return index>=0 && index<14 ? resources[index] : 0;
}
}
