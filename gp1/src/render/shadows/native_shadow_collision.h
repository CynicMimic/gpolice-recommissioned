#ifndef GP_NATIVE_SHADOW_COLLISION_H
#define GP_NATIVE_SHADOW_COLLISION_H
#include "native_shadow_mesh.h"
#include <stdint.h>
/* Guest original collision 47FEF4, on the engine thread only. `context` points
 * to the current player's OEM world index; no candidate is cached across calls. */
int gp_native_shadow_collision_query(void *context,const int32_t origin[3],
    uint32_t max_distance,GPShadowReceiverHit *out);
#endif
