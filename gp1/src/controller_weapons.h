#ifndef GP_CONTROLLER_WEAPONS_H
#define GP_CONTROLLER_WEAPONS_H

#include <stdint.h>

/* Convert the WOJ pad's two fire buttons and cycle edge to OEM input. */
uint32_t gp_woj_weapon_actions(uint32_t pad, int flight);

#endif
