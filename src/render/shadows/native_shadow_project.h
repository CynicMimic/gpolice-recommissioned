#ifndef GP_NATIVE_SHADOW_PROJECT_H
#define GP_NATIVE_SHADOW_PROJECT_H
#include "native_shadow_mesh.h"
#include "engine_geometry.h"

enum { GP_NATIVE_SHADOW_PROJECT_VERTICES=GP_NATIVE_SHADOW_MAX_TRIANGLES*5,
       GP_NATIVE_SHADOW_PROJECT_INDICES=GP_NATIVE_SHADOW_MAX_TRIANGLES*9 };
typedef struct gp_native_shadow_geometry gp_native_shadow_geometry;
typedef struct {
    int32_t position[3];
    int16_t matrix[9]; /* Same world-to-camera Q14 matrix as 53DEA4. */
    int16_t focal_x,focal_y; /* OEM 53E05C/53E05E. */
    gp_engine_view view;
} gp_native_shadow_camera;
gp_native_shadow_geometry *gp_native_shadow_geometry_create(void);
void gp_native_shadow_geometry_destroy(gp_native_shadow_geometry *geometry);
/* Bounded owned snapshot for deferring a source-record draw within one frame. */
int gp_native_shadow_geometry_copy(gp_native_shadow_geometry *destination,
    const gp_native_shadow_geometry *source);
/* Transforms world receiver triangles directly into native projected vertices.
 * The camera-space integer transform and IDIV/SAR projection follow the proven
 * world_options.c convention; depth uses its result/16 projected domain.
 * Native near/far clipping bounds enhancement data. */
int gp_native_shadow_project_mesh(gp_native_shadow_geometry *geometry,
    const gp_native_shadow_mesh *mesh,const gp_native_shadow_camera *camera);
size_t gp_native_shadow_vertex_count(const gp_native_shadow_geometry *geometry);
size_t gp_native_shadow_index_count(const gp_native_shadow_geometry *geometry);
const gp_render_vertex *gp_native_shadow_vertices(const gp_native_shadow_geometry *geometry);
const uint32_t *gp_native_shadow_indices(const gp_native_shadow_geometry *geometry);
/* Explicit optional black alpha shadow material; does not mutate OEM state. */
int gp_native_shadow_submit(const gp_native_shadow_geometry *geometry);
#endif
