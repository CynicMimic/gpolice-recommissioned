#ifndef GP_NATIVE_SHADOW_SURFACES_H
#define GP_NATIVE_SHADOW_SURFACES_H
#include "native_shadow_project.h"
#include "silhouette.h"
#include "native_shadow_stencil.h"
typedef struct gp_native_shadow_surfaces gp_native_shadow_surfaces;
gp_native_shadow_surfaces *gp_native_shadow_surfaces_create(void);
gp_native_shadow_surfaces *gp_native_shadow_surfaces_create_scene(void);
void gp_native_shadow_surfaces_begin_scene(gp_native_shadow_surfaces *s,
    const gp_native_shadow_camera *camera);
/* Ownership applies to subsequent captured faces; zero is static world. */
void gp_native_shadow_surfaces_owner(gp_native_shadow_surfaces *,uint32_t owner);
void gp_native_shadow_surfaces_exclude(gp_native_shadow_surfaces *,uint32_t owner);
void gp_native_shadow_surfaces_destroy(gp_native_shadow_surfaces *s);
void gp_native_shadow_surfaces_begin(gp_native_shadow_surfaces *s,
    const gp_native_shadow_camera *camera,const int32_t caster[3],double ceiling);
void gp_native_shadow_surfaces_add(gp_native_shadow_surfaces *s,
    const gp_render_vertex *v,size_t n,const uint32_t *indices,size_t count);
/* Decode once, retaining each collector's original filters/order/capacity. */
void gp_native_shadow_surfaces_add_pair(gp_native_shadow_surfaces *a,
    gp_native_shadow_surfaces *b,const gp_render_vertex *v,size_t n,
    const uint32_t *indices,size_t count);
/* Tests: 1 when vertices are unprojected two at a time; and the number of
 * vertices whose paired and one-at-a-time unprojection differ bit for bit,
 * or SIZE_MAX for a camera the collector rejects. kept, when given, gains
 * the number of usable vertices. */
int gp_native_shadow_surfaces_unproject_paired(void);
size_t gp_native_shadow_surfaces_unproject_check(const gp_native_shadow_camera *,const gp_render_vertex *,size_t n,size_t *kept);
/* Build an exact broad phase after collection; failure falls back to scanning. */
void gp_native_shadow_surfaces_index(gp_native_shadow_surfaces *s);
size_t gp_native_shadow_surfaces_count(const gp_native_shadow_surfaces *s);
int gp_native_shadow_surfaces_query(void *s,const int32_t origin[3],
    uint32_t distance,GPShadowReceiverHit *hit);
int gp_native_shadow_surfaces_mesh(const gp_native_shadow_surfaces *s,const GPShadowMask *mask,unsigned opacity,
    GPShadowReceiverTriangle *out,size_t capacity,size_t *count);
int gp_native_shadow_surfaces_silhouette(const gp_native_shadow_surfaces *s,const GPShadowSilhouette *shape,
    unsigned opacity,GPShadowReceiverTriangle *out,size_t capacity,size_t *count);
int gp_native_shadow_surfaces_receive(const gp_native_shadow_surfaces *s,
    const GPShadowSilhouette *shape,double ceiling,unsigned opacity,
    GPShadowReceiverTriangle *out,size_t capacity,size_t *count);
/* Exact first receiver along a downward ray, excluding the caster's owner.
 * The lower-level receive routine above retains all intersected planes. */
int gp_native_shadow_surfaces_silhouette_first(const gp_native_shadow_surfaces *,
    const GPShadowSilhouette *,unsigned opacity,GPShadowReceiverTriangle *,size_t,size_t *);
int gp_native_shadow_surfaces_receive_first(const gp_native_shadow_surfaces *s,
    const GPShadowSilhouette *shape,double ceiling,unsigned opacity,
    GPShadowReceiverTriangle *out,size_t capacity,size_t *count);
int gp_native_shadow_surfaces_overlap(gp_native_shadow_surfaces *,double minx,double maxx,
    double minz,double maxz,double ceiling);
/* Coarse whole-triangle selection; GPU does coverage and first-hit work. */
int gp_native_shadow_surfaces_stencil(gp_native_shadow_surfaces *,double,double,
    double,double,double,gp_shadow_stencil_receiver *,size_t,size_t *);
/* Cockpit shadows: world triangles that can catch a shadow above the cockpit. */
int gp_native_shadow_surfaces_blockers(gp_native_shadow_surfaces *,double minx,double maxx,
    double minz,double maxz,double floor,double ceiling,uint32_t a,uint32_t b,
    double (*out)[3][3],size_t capacity,size_t *count);
/* Receiver thread (docs/GPU-RESIDENT-GEOMETRY.md#receiver-thread). Configure
 * before creating any set: GP_RECEIVER_THREAD (auto, on, off) and
 * GP_RECEIVER_ORACLE=1. Returns 1 when the worker runs. Stop after destroying
 * every set. Without a configure call every step runs inline. */
int gp_native_shadow_surfaces_thread_configure(void);
void gp_native_shadow_surfaces_thread_stop(void);
void gp_native_shadow_surfaces_thread_counts(uint64_t *steps,uint64_t *faces,uint64_t *waits,uint64_t *compared);
#endif
