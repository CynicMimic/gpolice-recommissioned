#ifndef GP_NATIVE_SHADOW_STENCIL_H
#define GP_NATIVE_SHADOW_STENCIL_H
#include "native_shadow_project.h"
#include "vehicle_sources.h"
/* Whole, opaque receiver triangles: exact original screen coordinates plus
 * world coordinates for GPU extrusion. No CPU silhouette clipping is needed. */
typedef struct { float world[3],screen[4]; } gp_shadow_stencil_vertex;
typedef struct { gp_shadow_stencil_vertex v[3]; } gp_shadow_stencil_receiver;
/* One vehicle shadow in a batch. Its receivers are receivers[first..first+count)
 * of the batch array; casters are drawn in array order. */
typedef struct {
    const gp_vehicle_source *source;
    int32_t origin[3];int16_t basis[9];uint16_t scale;
    double ceiling,footprint[4];
    size_t first,count;unsigned opacity;
} gp_shadow_stencil_caster;
/* Draws every caster of a batch with one receiver upload. Consecutive casters
 * whose screen rectangles do not overlap share framebuffer and state changes;
 * each keeps its own scissor, coverage, mask, filter and composite, so pixels
 * match one-at-a-time submission. Overlapping casters start a new group and
 * still darken twice, in order. */
typedef int (*gp_shadow_stencil_draw)(const gp_native_shadow_camera *,
    const gp_shadow_stencil_caster *,size_t casters,const gp_shadow_stencil_receiver *,size_t receivers);
int gp_render_shadow_stencil_available(void);
int gp_render_shadow_stencil(const gp_native_shadow_camera *,
    const gp_shadow_stencil_caster *,size_t casters,const gp_shadow_stencil_receiver *,size_t receivers);
#endif
