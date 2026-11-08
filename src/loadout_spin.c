#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "loadout_spin.h"
#include <time.h>

enum { OEM_STEP = 0x164, REFERENCE_FPS = 30, MAX_GAP_MS = 250 };

uint16_t gp_loadout_spin_step(gp_loadout_spin_state *state, uint32_t object,
                              uint16_t angle, uint32_t now_ms) {
    if (!state->active || state->object != object || state->last_angle != angle) {
        *state = (gp_loadout_spin_state){.object=object,.last_ms=now_ms,
                                           .last_angle=angle,.active=1};
        return angle;
    }
    uint32_t elapsed = now_ms - state->last_ms; /* unsigned clock wrap */
    state->last_ms = now_ms;
    if (elapsed > MAX_GAP_MS) {
        state->remainder = 0; /* returning from pause/focus loss cannot jump */
        return angle;
    }
    uint32_t scaled = state->remainder + elapsed * OEM_STEP * REFERENCE_FPS;
    state->remainder = scaled % 1000;
    state->last_angle = (uint16_t)(angle + scaled / 1000);
    return state->last_angle;
}

static uint16_t next(gp_loadout_spin_state *state, uint32_t object, uint16_t angle) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return angle;
    uint64_t ms = (uint64_t)now.tv_sec * 1000u + (uint64_t)now.tv_nsec / 1000000u;
    return gp_loadout_spin_step(state, object, angle, (uint32_t)ms);
}

uint16_t gp_loadout_spin_next(uint32_t object, uint16_t angle) {
    static gp_loadout_spin_state state;
    return next(&state, object, angle);
}
uint16_t gp_briefing_spin_next(uint32_t object, uint16_t angle) {
    static gp_loadout_spin_state state;
    return next(&state, object, angle);
}
