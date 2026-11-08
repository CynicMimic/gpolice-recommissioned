#ifndef GP_NATIVE_SHADOW_CASTERS_H
#define GP_NATIVE_SHADOW_CASTERS_H
#include "vehicle_sources.h"
/* Model lifetime, not visibility, owns membership. These hooks must run even
 * while shadows are disabled so enabling F4 does not require seeing a model. */
void gp_native_shadow_caster_created(uint32_t model);
void gp_native_shadow_caster_destroyed(uint32_t model);
typedef struct {
    int (*read)(uint32_t,void *,size_t);
    void (*refresh)(uint32_t model,uint32_t tick);
    int (*seen)(void *,uint32_t model);
    void (*emit)(void *,uint32_t,const gp_vehicle_source *,const int32_t [3],const int16_t [9],uint16_t);
    void *context;
    int (*allowed)(uint32_t model,const gp_vehicle_source *);
} gp_native_shadow_caster_io;
/* Collapse model-parent chains to the vehicle entity, without grouping every
 * entity under a shared world/manager. Zero signals an unreadable/cyclic chain. */
uint32_t gp_native_shadow_caster_owner(int (*read)(uint32_t,void *,size_t),uint32_t model);
/* Resolve the original polygon selector and subtract its local pivot in the
 * current basis/scale. Updates origin only on success; geometry stays immutable. */
const gp_vehicle_source *gp_native_shadow_caster_shape(int (*read)(uint32_t,void *,size_t),
    const gp_vehicle_source *,uint32_t face,uint32_t transform,
    const int16_t basis[9],uint16_t scale,int32_t origin[3]);
/* The non-player policy uses runtime ownership, not a model-name guess. */
int gp_native_shadow_caster_allowed(int (*read)(uint32_t,void *,size_t),
    uint32_t model,const gp_vehicle_source *,unsigned setting);
size_t gp_native_shadow_casters_collect(const gp_native_shadow_caster_io *,uint32_t player,uint32_t tick);
size_t gp_native_shadow_casters_count(void);
/* Animation-only visibility: a catalogued live caster within selected draw
 * distance needs its original pose animation even if its mesh is not drawn.
 * The flag owner may be the spatial component (vtable 51E244, model at +18).
 * Returns its live model, or zero. Does not write flags or submit geometry. */
uint32_t gp_native_shadow_caster_needs_animation(const gp_native_shadow_caster_io *,
    uint32_t flag_owner,uint32_t player,uint32_t tick,const int32_t camera[3],uint32_t distance);
#endif
