#ifndef GP_DEMO_BAR_H
#define GP_DEMO_BAR_H
#include <stdint.h>
#include "input_host.h"
/* These calls share the existing machine lock and single DirectInput sample.
 * Visibility is a local preference, independent of playback state. */
void gp_demo_bar_configure(int visible);
void gp_demo_bar_set_visible(int visible);
int gp_demo_bar_visible(void);
void gp_demo_bar_reset(void);
/* Playback-only keys: K play/pause, H visibility, Left/Right five seconds,
 * Home/End start/end. Left Alt temporarily gives the bar its relative pointer.
 * Return one only while the pointer owns input: suppress spectator movement
 * and look for that sample. No host input polling or capture changes occur. */
int gp_demo_bar_input(const uint8_t keys[256],const struct gp_input_sample *sample,
                      int focused,unsigned generation);
int gp_demo_bar_draw(int width,int height);
#endif
