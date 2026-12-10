#ifndef GP_ATTRACT_LOG_H
#define GP_ATTRACT_LOG_H
#include <stdint.h>
#include "config.h"
/* [Diagnostics] AttractLog: a step-by-step text log of every shipped
 * menu-idle demo, and of any other replay so a missed attract scope shows
 * (docs/ATTRACT-DEMOS.md#diagnostic-log). Off by default; when
 * off every entry point returns at once. It reads guest state and never
 * writes it. Its buffered file writes still take host time, and work in
 * each host frame outside the recorded steps also draws from the gameplay
 * generator, so like any other host load it can shift which values the
 * recorded steps receive. */
void gp_attract_log_configure(int enabled,const char *config_path,const GPConfig *config);
/* Mission/restart seam 0x458293, after the attract scope is known, and
 * common teardown 0x458c2a (through gp_ship_collision_set_mission_hook). */
void gp_attract_log_mission_begin(int shipped_demo);
void gp_attract_log_teardown(void);
void gp_attract_log_mission_event(int begin,int shipped_demo);
/* Original playback routine 0x4684A0: entry, record buffer, after the record
 * is read (0x4685CF) and after the step (0x468603). */
void gp_attract_log_frame(void);
void gp_attract_log_buffer(uint32_t buffer);
void gp_attract_log_record(void);
void gp_attract_log_step(void);
/* Every presented frame; follows the frontend after a demo ends. */
void gp_attract_log_present(int game,int drawable_width,int drawable_height,const char *vendor,
                            const char *renderer,const char *version);
#endif
