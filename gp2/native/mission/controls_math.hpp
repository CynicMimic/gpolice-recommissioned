#pragma once
// The first G-Police port's mouse, wheel and stick arithmetic, carried over
// unchanged (its src/controls_mouse_math.h, src/controls_wheel.h and
// src/dinput.c accumulate_look). See docs/CONTROLS.md.
//
// Angles are the games' shared 65536-units-a-turn angle. At 100% one mouse
// count is 0.15 degrees, and a fully deflected look stick at 600 counts a
// second turns 90 degrees a second.
#include <cstdint>

namespace woj::controls {

// One mouse displacement in angle units. Fractions carry in `remainder`, so
// small motions and different event grouping give the same total turn.
inline int mouse_angle(int delta,unsigned sensitivity,std::int64_t& remainder) {
    const std::int64_t value=remainder+std::int64_t(delta)*sensitivity*65536;
    const int whole=int(value/240000);
    remainder=value%240000;
    return whole;
}

// The first game discards a poll that reports more than this many counts on
// either axis (a cursor warp, not a hand movement).
inline constexpr int mouse_outlier=4096;

// One scaled stick value (-32767..32767, after the dead zone) held for
// `milliseconds`, at `counts_per_second` look counts a second, in angle units.
inline int stick_angle(int stick,int counts_per_second,int milliseconds,std::int64_t& remainder) {
    constexpr std::int64_t divisor=std::int64_t(32767)*1000*2400;
    const std::int64_t units=std::int64_t(stick)*counts_per_second*milliseconds*65536+remainder;
    remainder=units%divisor;
    return int(units/divisor);
}

// A raw SDL axis value with the dead zone removed and the rest rescaled to
// the full range, as the first game's pad_axis.
inline int stick_value(int value,int deadzone) {
    int magnitude=value<0?-value:value;
    if(magnitude<=deadzone)return 0;
    if(magnitude>32767)magnitude=32767;
    return (value<0?-1:1)*(magnitude-deadzone)*32767/(32767-deadzone);
}

// The wheel limiter. One full 120-unit detent requests one step; a fast burst
// collapses into one, input during the cooldown is discarded, and no backlog
// carries into later quiet fields. Returns +1 (up or right), -1 or 0.
struct WheelStep {
    int remainder=0;
    std::uint32_t last_step=0;
    bool has_step=false, release=false;
    void reset() {*this=WheelStep{};}
    int step(int delta,std::uint32_t now,unsigned interval) {
        const bool released=release;
        release=false;
        if(has_step && std::uint32_t(now-last_step)<interval) {remainder=0;return 0;}
        if(released || delta<-1920 || delta>1920 || !delta)return 0;
        if((delta>0 && remainder<0) || (delta<0 && remainder>0))remainder=0;
        remainder+=delta;
        if(remainder>-120 && remainder<120)return 0;
        const int event=remainder>0?1:-1;
        remainder=0;
        last_step=now;
        has_step=release=true;
        return event;
    }
};

} // namespace woj::controls
