#ifndef GP_LOADOUT_SPIN_H
#define GP_LOADOUT_SPIN_H

#include <stdint.h>

typedef struct {
    uint32_t object;
    uint32_t last_ms;
    uint32_t remainder;
    uint16_t last_angle;
    int active;
} gp_loadout_spin_state;

/* The OEM loadout callback adds 0x164 to the preview angle per drawn frame.
 * Preserve its approximate 30 FPS angular rate, independent of presentation. */
uint16_t gp_loadout_spin_step(gp_loadout_spin_state *state, uint32_t object,
                              uint16_t angle, uint32_t now_ms);
uint16_t gp_loadout_spin_next(uint32_t object, uint16_t angle);

uint16_t gp_briefing_spin_next(uint32_t object, uint16_t angle);

#endif
