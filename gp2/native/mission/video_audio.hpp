#pragma once
#include <cstdint>
namespace woj::mission {
// FRONT797ec..798e0: the CD input uses a fixed 160/256 level, independent
// of the music slider, with original per-frame lead-in/tail fades.
inline int pal_movie_volume(std::uint64_t frame,std::uint64_t count) {
    const auto counter=frame+2;
    if(counter<5)return 0;
    if(counter<20)return int(160*(counter-5)/15);
    if(count<17 || counter>count-17) {
        if(counter+2>=count)return 0;
        return int(160*(count-counter-2)/15);
    }
    return 160;
}
inline std::int16_t pal_movie_sample(std::int16_t sample,int level) {
    const int value=int(sample)*level;
    // The retained original SPU CD path multiplies signed samples then >>15
    // by the register level<<7. Preserve negative rounding without relying
    // on implementation-defined right shifts.
    return std::int16_t(value>=0?value/256:-((-value+255)/256));
}
}
