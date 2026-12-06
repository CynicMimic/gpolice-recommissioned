#include "loadout_spin.h"
#include <assert.h>
#include <limits.h>
#include <stdint.h>
#include <time.h>

static uint32_t clock_ms;
int clock_gettime(clockid_t id, struct timespec *now) {
    assert(id==CLOCK_MONOTONIC);
    now->tv_sec=clock_ms/1000;now->tv_nsec=(clock_ms%1000)*1000000;
    return 0;
}


static uint16_t after_ten_seconds(unsigned fps) {
    gp_loadout_spin_state state = {0};
    uint16_t angle = gp_loadout_spin_step(&state, 0x10000100, 0, 1000);
    for (unsigned frame = 1; frame <= fps * 10; ++frame) {
        uint32_t ms = 1000 + (uint32_t)((uint64_t)frame * 10000 / (fps * 10));
        angle = gp_loadout_spin_step(&state, 0x10000100, angle, ms);
    }
    return angle;
}

int main(void) {
    gp_loadout_spin_state state = {0};
    assert(gp_loadout_spin_step(&state, 0x10000100, 900, 100) == 900);
    assert(gp_loadout_spin_step(&state, 0x10000100, 900, 100) == 900);
    assert(gp_loadout_spin_step(&state, 0x10000100, 900, 200) == 1968);
    assert(gp_loadout_spin_step(&state, 0x10000100, 1968, 500) == 1968);
    assert(gp_loadout_spin_step(&state, 0x10000100, 1968, 600) == 3036);
    assert(gp_loadout_spin_step(&state, 0x10000200, 3000, 601) == 3000);
    assert(gp_loadout_spin_step(&state, 0x10000200, 123, 602) == 123);
    assert(gp_loadout_spin_step(&state, 0x10000200, 123, 603) == 133);

    gp_loadout_spin_state wrap = {0};
    assert(gp_loadout_spin_step(&wrap, 1, 65000, UINT32_MAX-20) == 65000);
    assert(gp_loadout_spin_step(&wrap, 1, 65000, 79) == 532);

    assert(after_ten_seconds(30) == 41264);
    assert(after_ten_seconds(60) == 41264);
    assert(after_ten_seconds(120) == 41264);
    assert(after_ten_seconds(240) == 41264);
    /* Interleaved real callbacks keep independent clocks at each cadence. */
    const unsigned rates[]={30,60,120,240};
    for(unsigned test=0;test<4;test++){
        uint16_t weapon=0,briefing=0;
        clock_ms=1000;
        weapon=gp_loadout_spin_next(100+test,weapon);
        briefing=gp_briefing_spin_next(200+test,briefing);
        for(unsigned frame=1;frame<=rates[test]*10;frame++){
            clock_ms=1000+(uint64_t)frame*1000/rates[test];
            weapon=gp_loadout_spin_next(100+test,weapon);
            briefing=gp_briefing_spin_next(200+test,briefing);
            assert(weapon==briefing);
        }
        assert(briefing==41264);
    }
    return 0;
}
