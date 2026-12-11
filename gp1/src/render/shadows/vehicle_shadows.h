#ifndef GP_VEHICLE_SHADOWS_H
#define GP_VEHICLE_SHADOWS_H
#include "vehicle_sources.h"
#include "native_shadow_surfaces.h"
#include "cockpit_shadows.h"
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
/* Cockpit shadows (docs/SHADOWS.md#cockpit-shadows). This frame's casters
 * other than the player's craft, with their distance-faded opacity; returns
 * how many there are, filling at most capacity. player: the craft's owner,
 * whose own hull never catches a cockpit shadow. */
size_t gp_vehicle_shadows_cockpit_casters(gp_vehicle_shadows *,unsigned opacity,uint32_t player,
    gp_cockpit_caster *out,size_t capacity);
/* Whether any of those casters could shade a cockpit that lies within reach
 * world units of eye along every axis: its ceiling is above eye[1]-reach and
 * its footprint reaches that square. When none can, the cockpit need not be
 * captured: gp_cockpit_shadows_finish would find no caster near it. */
int gp_vehicle_shadows_cockpit_near(const gp_vehicle_shadows *,unsigned opacity,uint32_t player,
    const int32_t eye[3],double reach);
/* A gp_cockpit_blockers over this frame's world surfaces; context is the manager. */
int gp_vehicle_shadows_cockpit_blockers(void *context,double minx,double maxx,double minz,double maxz,
    double floor,double ceiling,uint32_t owner,double (**out)[3][3],size_t *count);
#endif
