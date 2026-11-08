#ifndef GP_SHIP_COLLISIONS_H
#define GP_SHIP_COLLISIONS_H
#include <stdint.h>
/* Call once after loading the OEM snapshot, before creating any colliders. */
int gp_ship_collisions_configure(int enabled);
uint32_t gp_ship_collision_player_mask(uint32_t mask);
uint32_t gp_ship_collision_civilian_damage(uint32_t owner,uint32_t contact,
                                         uint32_t time,uint32_t original_damage);
#endif
