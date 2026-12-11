#ifndef GP_NATIVE_SHADOW_LIVE_H
#define GP_NATIVE_SHADOW_LIVE_H
#include <stdint.h>
#include "native_shadow_casters.h"
/* INI shadow policy. Configure only for an attached
 * native renderer. The player transform already contains flight bank. */
int gp_native_shadow_live_configure(unsigned setting,unsigned distance_percent,unsigned opacity);
void gp_native_shadow_live_detach(void);
/* Session-only F4 debug input. No configuration writes; release is required
 * after menu/focus/generation transitions. Works in flight and free camera. */
void gp_native_shadow_debug_input(int down,int active,unsigned generation);
void gp_native_shadow_debug_suspend(void);
/* Only original animation visibility queries may use this. The returned bit
 * must be journaled for demos; never store it in the model's visibility flags. */
uint8_t gp_native_shadow_animation_visibility(uint32_t flags,uint8_t current);
/* Source 440CDF after original player-shadow pose update. */
void gp_native_shadow_live_update(uint32_t tick);
/* Source 47A51C/47A526 around original synchronous queue/direct draw. */
void gp_native_shadow_live_queue_begin(uint32_t record);
void gp_native_shadow_live_queue_end(void);
/* Resolved 487988 shape record: includes deferred queue consumption. */
void gp_native_shadow_live_draw_begin(uint32_t record);
void gp_native_shadow_live_draw_end(void);
/* The engine frame owner brackets a bounded deferred world shadow draw. */
void gp_native_shadow_live_frame_begin(int game_phase);
/* Original 458A44 joins the world/grid branch before cockpit and HUD. */
void gp_native_shadow_live_world_complete(void);
/* Shadows inside the cockpit at Medium and above (docs/SHADOWS.md#cockpit-shadows):
 * the integration brackets the original cockpit draw (450400 at 458A85). */
void gp_native_shadow_live_cockpit_begin(void);
void gp_native_shadow_live_cockpit_finish(void);
void gp_native_shadow_live_frame_end(void);
#endif
