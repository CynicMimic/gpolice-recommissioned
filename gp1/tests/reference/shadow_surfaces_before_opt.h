#ifndef GP_REFERENCE_SURFACES_H
#define GP_REFERENCE_SURFACES_H
#include "native_shadow_project.h"
#include "silhouette.h"
typedef struct reference_surfaces reference_surfaces;
reference_surfaces *reference_surfaces_create(void);
reference_surfaces *reference_surfaces_create_scene(void);
void reference_surfaces_begin_scene(reference_surfaces *s,
    const gp_native_shadow_camera *camera);
void reference_surfaces_destroy(reference_surfaces *s);
void reference_surfaces_begin(reference_surfaces *s,
    const gp_native_shadow_camera *camera,const int32_t caster[3],double ceiling);
void reference_surfaces_add(reference_surfaces *s,
    const gp_render_vertex *v,size_t n,const uint32_t *indices,size_t count);
size_t reference_surfaces_count(const reference_surfaces *s);
int reference_surfaces_query(void *s,const int32_t origin[3],
    uint32_t distance,GPShadowReceiverHit *hit);
int reference_surfaces_mesh(const reference_surfaces *s,const GPShadowMask *mask,unsigned opacity,
    GPShadowReceiverTriangle *out,size_t capacity,size_t *count);
int reference_surfaces_silhouette(const reference_surfaces *s,const GPShadowSilhouette *shape,
    unsigned opacity,GPShadowReceiverTriangle *out,size_t capacity,size_t *count);
int reference_surfaces_receive(const reference_surfaces *s,
    const GPShadowSilhouette *shape,double ceiling,unsigned opacity,
    GPShadowReceiverTriangle *out,size_t capacity,size_t *count);
int reference_silhouette_receive(const GPShadowSilhouette *,const double [3][3],double,double,unsigned,GPShadowReceiverTriangle *,size_t,size_t *);
#endif
