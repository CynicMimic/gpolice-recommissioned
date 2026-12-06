#pragma once

namespace woj::mission {
// MAING800190b0 retains the simulation;800abf38 draws the mode3 subtractive fade.
inline constexpr int movie_tail_clocks=15000,movie_fade_delay=12000,movie_fade_duration=3000;
inline int movie_fade_intensity(int now,int start) {
    return start<0 || now<start || now-start>=movie_fade_duration ? 0 :
           (now-start)*255/movie_fade_duration;
}
}
