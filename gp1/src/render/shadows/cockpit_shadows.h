#ifndef GP_COCKPIT_SHADOWS_H
#define GP_COCKPIT_SHADOWS_H
/* Shadows inside the cockpit (docs/SHADOWS.md#cockpit-shadows). At Medium
 * and above, a craft above the player darkens the cockpit interior with the
 * world's straight-down shadow, at the size it has in the world: the cockpit
 * is drawn at the player's transform through the world camera, so its faces
 * unproject to their true world positions.
 *
 * The cockpit draws without depth, in order (painter's order). Its triangles
 * are captured as drawn; finish() finds, for each caster, the parts of each
 * face below the caster's ceiling and inside the vertical column under one of
 * its triangles, less what a world surface in between catches first. The
 * renderer replays the faces in order into one stencil bit: each face clears
 * the bit where it is drawn, then marks its own shadow pieces, so a later face
 * hides the shadow on an earlier one exactly as it hides its colour. Faces
 * are grouped into runs whose result equals drawing them one by one. Every
 * marked pixel is then darkened once, as the world's composite does. Texels
 * of the reviewed screen and lamp images (cockpit_lit_catalog.h) never mark. */
#include "native_shadow_project.h"
#include <stddef.h>
#include <stdint.h>

/* One caster other than the player's craft: its shadow source, placed as in
 * vehicle_shadows.c. ceiling is the world height below which its shadow
 * falls; opacity is 0..255 after the distance fade. */
typedef struct {
    const double (*vertices)[3];const uint16_t (*triangles)[3];unsigned nv,nt;
    int32_t origin[3];int16_t basis[9];uint16_t scale;
    double ceiling;unsigned opacity;uint32_t owner;
} gp_cockpit_caster;
/* World triangles (world coordinates) that may catch a caster's shadow above
 * the cockpit: inside the x/z box, reaching above floor and starting below
 * ceiling, excluding the caster's owner and the player's craft. Returns 0 when
 * the selection is unavailable (the caster then casts no cockpit shadow). */
typedef int (*gp_cockpit_blockers)(void *context,double minx,double maxx,double minz,double maxz,
    double floor,double ceiling,uint32_t owner,double (**out)[3][3],size_t *count);

/* Renderer commands. Vertices are triangles in the cockpit's own projected
 * form (gp_render_vertex). Each shade runs runs[] in order; each run draws its
 * clears (stencil bit to 0 where drawn) and then its marks (bit to 1). A draw
 * samples texture when cutout (discard where the image's alpha < 0.5) or lit
 * (discard where the image's lit mask is set). Then the bit's pixels inside
 * bounds (logical x0,y0,x1,y1) are darkened by opacity/255 and the bit
 * cleared. */
typedef struct {uint32_t texture;uint8_t cutout,lit;uint32_t first,count;} gp_cockpit_shadow_draw;
typedef struct {uint32_t clears,marks;} gp_cockpit_shadow_run;
typedef struct {unsigned opacity;uint32_t runs;float bounds[4];} gp_cockpit_shadow_shade;
typedef int (*gp_cockpit_shadow_render)(const gp_render_vertex *,size_t,const gp_cockpit_shadow_draw *,size_t,
    const gp_cockpit_shadow_run *,size_t,const gp_cockpit_shadow_shade *,size_t);

/* Diagnostics: casters near the cockpit, and the drawn cockpit's extent in
 * the camera's axes (x right, y up, z ahead; x0,y0,z0,x1,y1,z1), before the
 * world scale is applied. */
typedef struct {unsigned faces,casters,shades,pieces,runs,draws;float box[6];} gp_cockpit_shadow_stats;
typedef struct gp_cockpit_shadows gp_cockpit_shadows;
gp_cockpit_shadows *gp_cockpit_shadows_create(void);
void gp_cockpit_shadows_destroy(gp_cockpit_shadows *);
/* Start a cockpit: forget the previous faces. */
void gp_cockpit_shadows_begin(gp_cockpit_shadows *);
/* One opaque cockpit draw, in drawing order. lit: the texture has a lit mask.
 * Returns 0 when memory runs out (finish() then fails). */
int gp_cockpit_shadows_capture(gp_cockpit_shadows *,uint32_t texture,int cutout,int lit,
    const gp_render_vertex *v,size_t n,const uint32_t *indices,size_t count);
/* camera: the one the cockpit was drawn through. scale_x/scale_y: drawable
 * pixels per logical pixel (run ordering). world_scale: drawn cockpit units
 * per world unit; the cockpit is drawn larger than the craft it sits in, and
 * dividing its position about the eye by this gives the same picture at the
 * cockpit's place in the world. Returns 0 on failure; error names it. */
int gp_cockpit_shadows_finish(gp_cockpit_shadows *,const gp_native_shadow_camera *camera,double scale_x,double scale_y,double world_scale,
    const gp_cockpit_caster *casters,size_t count,gp_cockpit_blockers blockers,void *context,
    gp_cockpit_shadow_render render,gp_cockpit_shadow_stats *stats,const char **error);
/* Renderer (shadows/cockpit_shadow_render.inc). available: the scene has a
 * stencil bit for this pass (logged once when not). */
int gp_render_cockpit_shadows_available(void);
int gp_render_cockpit_shadows(const gp_render_vertex *,size_t,const gp_cockpit_shadow_draw *,size_t,
    const gp_cockpit_shadow_run *,size_t,const gp_cockpit_shadow_shade *,size_t);
int gp_render_texture_cockpit_lit(uint32_t handle,const uint8_t *mask,size_t bytes,float gain);
int gp_render_texture_has_cockpit_lit(uint32_t handle);
#endif
