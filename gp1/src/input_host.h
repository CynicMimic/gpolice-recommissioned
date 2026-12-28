#ifndef GP_INPUT_HOST_H
#define GP_INPUT_HOST_H
#include <stdint.h>
#include "config.h"
/* Side-channel observation of the game's single DI poll, never a second
 * relative-motion consumer. Focus/acquisition generation prevents stale data. */
struct gp_input_sample {
    int32_t x,y,wheel;
    unsigned buttons,valid,generation,serial;
    uint8_t extra_buttons[32];
    int32_t wheel_x;
};
/* Native policy for nonexclusive hidden-cursor flight. Explicit exclusive
 * acquisition still captures; focus loss and unacquire still release. */
void gp_input_capture_flight(int enabled);
/* Native settings scope: game-drawn target, preserving the ordinary DI capture policy. */
void gp_input_menu_pointer(int active);
void gp_input_snapshot(uint8_t keys[256],unsigned *buttons,int *focused,unsigned *generation);
/* A native modal menu owns queued keyboard/mouse events until key release.
 * Discard its buffered events without changing physical held state or motion
 * awaiting the original frontend mouse poll. */
void gp_input_discard_menu_events(void);
void gp_input_last_mouse(struct gp_input_sample *sample);
void gp_input_controller_rumble(uint16_t strength,unsigned milliseconds);
void gp_input_force_flight(int live);
void gp_input_shutdown_feedback(void);
void gp_input_controller_configure(const GPConfig *config);
/* Host-only commands. controls.c consumes these before publishing the
 * OEM action bits; the game never sees these values directly. */
enum {
    GP_PAD_PRIMARY_FIRE    = 1u << 24,
    GP_PAD_SECONDARY_FIRE  = 1u << 25,
    GP_PAD_CYCLE_SECONDARY = 1u << 26,
    GP_PAD_STRAFE_LEFT     = 1u << 27,
    GP_PAD_STRAFE_RIGHT    = 1u << 28,
    GP_PAD_WOJ_ACTIVE      = 1u << 29,
    GP_PAD_PREV_SECONDARY  = 1u << 30
};
#define GP_PAD_EXTENSIONS (GP_PAD_PREV_SECONDARY | GP_PAD_PRIMARY_FIRE | GP_PAD_SECONDARY_FIRE | GP_PAD_CYCLE_SECONDARY | GP_PAD_STRAFE_LEFT | GP_PAD_STRAFE_RIGHT | GP_PAD_WOJ_ACTIVE)
uint32_t gp_input_controller_actions(int flight,int skip);
/* One accumulated angular displacement from the preceding flight poll. */
void gp_input_controller_look(int *yaw,int *pitch);
int gp_input_controller_movie_skip(int movie);
#endif
