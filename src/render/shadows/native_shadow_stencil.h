#ifndef GP_NATIVE_SHADOW_STENCIL_H
#define GP_NATIVE_SHADOW_STENCIL_H
#include "native_shadow_project.h"
#include "vehicle_sources.h"
/* Whole, opaque receiver triangles: exact original screen coordinates plus
 * world coordinates for GPU extrusion. No CPU silhouette clipping is needed. */
typedef struct { float world[3],screen[4]; } gp_shadow_stencil_vertex;
typedef struct { gp_shadow_stencil_vertex v[3]; } gp_shadow_stencil_receiver;
typedef int (*gp_shadow_stencil_draw)(const gp_native_shadow_camera *,
    const gp_vehicle_source *,const int32_t [3],const int16_t [9],uint16_t,
    double,const double footprint[4],const gp_shadow_stencil_receiver *,size_t,unsigned);
int gp_render_shadow_stencil_available(void);
int gp_render_shadow_stencil(const gp_native_shadow_camera *,
    const gp_vehicle_source *,const int32_t [3],const int16_t [9],uint16_t,
    double,const double footprint[4],const gp_shadow_stencil_receiver *,size_t,unsigned);
#endif
