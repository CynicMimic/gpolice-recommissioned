#ifndef GP_VEHICLE_SHADOWS_H
#define GP_VEHICLE_SHADOWS_H
#include "vehicle_sources.h"
#include "native_shadow_surfaces.h"
typedef struct gp_vehicle_shadows gp_vehicle_shadows;
gp_vehicle_shadows *gp_vehicle_shadows_create(void);
void gp_vehicle_shadows_destroy(gp_vehicle_shadows *s);
/* Select before collecting casters. NULL retains the CPU reference path. */
int gp_vehicle_shadows_stencil(gp_vehicle_shadows *,gp_shadow_stencil_draw);
void gp_vehicle_shadows_distance(gp_vehicle_shadows *,uint32_t overall,unsigned percent);
void gp_vehicle_shadows_player(gp_vehicle_shadows *,uint32_t);
void gp_vehicle_shadows_begin(gp_vehicle_shadows *s);
void gp_vehicle_shadows_camera(gp_vehicle_shadows *s,const gp_native_shadow_camera *camera);
int gp_vehicle_shadows_add(gp_vehicle_shadows *s,uint32_t identity,const gp_vehicle_source *source,
    const int32_t origin[3],const int16_t basis[9],uint16_t scale);
void gp_vehicle_shadows_surface(gp_vehicle_shadows *s,const gp_render_vertex *v,size_t n,
    const uint32_t *indices,size_t count);
void gp_vehicle_shadows_surface_pair(gp_vehicle_shadows *s,gp_native_shadow_surfaces *player,
    const gp_render_vertex *v,size_t n,const uint32_t *indices,size_t count);
/* Group body and attached parts by their owning vehicle. */
void gp_vehicle_shadows_owner(gp_vehicle_shadows *,uint32_t model,uint32_t owner);
void gp_vehicle_shadows_receiver_owner(gp_vehicle_shadows *,uint32_t owner);
int gp_vehicle_shadows_submit(gp_vehicle_shadows *s,unsigned opacity,int trace);
int gp_vehicle_shadows_seen(const gp_vehicle_shadows *,uint32_t model);
/* Collection after visible receivers are complete: camera angle never culls a
 * caster; its downward footprint and the selected world distance do. */
int gp_vehicle_shadows_add_offscreen(gp_vehicle_shadows *,uint32_t,const gp_vehicle_source *,
    const int32_t [3],const int16_t [9],uint16_t,uint32_t distance);
#endif
