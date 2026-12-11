#ifndef GP_NATIVE_SHADOW_MESH_H
#define GP_NATIVE_SHADOW_MESH_H
#include "receiver-mesh.h"
#include "silhouette.h"
#include <stdint.h>

enum { GP_NATIVE_SHADOW_HAVOC=1, GP_NATIVE_SHADOW_VENOM=2,
       GP_NATIVE_SHADOW_MAX_TRIANGLES=4096 };
typedef struct gp_native_shadow_mesh gp_native_shadow_mesh;
typedef int (*gp_native_shadow_query)(void *context,const int32_t origin[3],
    uint32_t max_distance,GPShadowReceiverHit *out);
/* Owned, bounded C060 silhouette and sampled receiver geometry. No graphics
 * hook or old SHP/arena allocation is used. Each build replaces prior output. */
gp_native_shadow_mesh *gp_native_shadow_mesh_create(void);
void gp_native_shadow_mesh_destroy(gp_native_shadow_mesh *mesh);
int gp_native_shadow_mesh_prepare(gp_native_shadow_mesh *mesh,unsigned craft,
    const int32_t player_origin[3],const int16_t player_basis[9],
    gp_native_shadow_query query,void *query_context,unsigned opacity);
struct gp_native_shadow_surfaces;
/* Prefer already captured visible planes; retain collision preparation when
 * none are available. Refine again at world completion for later surfaces. */
int gp_native_shadow_mesh_prepare_visible(gp_native_shadow_mesh *mesh,unsigned craft,
    const int32_t origin[3],const int16_t basis[9],
    const struct gp_native_shadow_surfaces *surfaces,unsigned opacity);
int gp_native_shadow_mesh_receive_surfaces(gp_native_shadow_mesh *mesh,
    const struct gp_native_shadow_surfaces *surfaces,unsigned opacity);
int gp_native_shadow_mesh_receive_shape(gp_native_shadow_mesh *mesh,
    const struct gp_native_shadow_surfaces *surfaces,const GPShadowSilhouette *shape,
    double ceiling,unsigned opacity);
double gp_native_shadow_caster_floor(unsigned craft,const int32_t origin[3],const int16_t basis[9]);
/* The Havoc's or Venom's mesh bounds about its origin, in its own axes and
 * world units. The flight blur uses them to keep the player's craft sharp. */
int gp_native_shadow_craft_bounds(unsigned craft,int16_t low[3],int16_t high[3]);
size_t gp_native_shadow_mesh_count(const gp_native_shadow_mesh *mesh);
const GPShadowReceiverTriangle *gp_native_shadow_mesh_triangles(const gp_native_shadow_mesh *mesh);
const uint8_t *gp_native_shadow_mesh_face_alpha(const gp_native_shadow_mesh *mesh);
const GPShadowReceiverStats *gp_native_shadow_mesh_stats(const gp_native_shadow_mesh *mesh);
#endif
