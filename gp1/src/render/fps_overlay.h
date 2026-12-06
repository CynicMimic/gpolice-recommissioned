#ifndef GP_FPS_OVERLAY_H
#define GP_FPS_OVERLAY_H
#include "native_render.h"

typedef struct {
    int x,y,width,height; /* Nominal text cells in drawable pixels, including viewport origin. */
    unsigned scale; /* Drawable pixel scale: default 4, independent of resolution. */
    int bitmap,logical_x,logical_y; /* Reserved compatibility fields, always zero. */
} gp_fps_layout;
typedef struct {
    int enabled,tracking,ready,vector_text;
    unsigned stroke_percent;
    uint64_t fps_tenths,updates,resets,drawn_frames,presented_frames,last_present_ns;
    gp_fps_layout layout;
    char label[32];
} gp_fps_diagnostics;

/* Call before renderer startup or on a deliberate setting change. Invalid
 * stroke50..300 is rejected atomically. Defaults: enabled, stroke150, vector. */
int gp_fps_overlay_configure(int enabled,unsigned stroke_percent,int vector_text);
void gp_fps_overlay_reset(void);
/* Call after native present, including attempts that did not present a frame.
 * Counts and timestamps must be the renderer's actual returned information.
 * tracking includes gameplay only; the caller excludes menus, movies, loading and pause. */
void gp_fps_overlay_presented(const gp_render_info *info,int gameplay);
/* Call inside the active native engine frame, before end. font_scale overrides
 * vector scale in drawable pixels; 0 chooses fixed 24-pixel cells.
 * The counter always uses vector strokes, independently of HUD style. */
int gp_fps_overlay_draw(const gp_render_info *info,int gameplay,int hud_visible,unsigned font_scale);
/* Validate the actual drawable viewport; no original font or atlas dependency.
 * Invalid viewport, scale or fit returns 0 unchanged. */
int gp_fps_overlay_layout(const gp_render_info *info,unsigned font_scale,gp_fps_layout *out);
gp_fps_diagnostics gp_fps_overlay_diagnostics(void);
#endif
