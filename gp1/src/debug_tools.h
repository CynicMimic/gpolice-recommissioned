#ifndef GP_DEBUG_TOOLS_H
#define GP_DEBUG_TOOLS_H
#include <stdint.h>
/* Machine-lock callbacks. Only the verified main-menu branch and paused input
 * entry call these. Return nonzero to consume that original input update. */
int gp_debug_tools_frontend(void);
int gp_debug_tools_pause(void);
void gp_debug_tools_mission_start(void);
void gp_debug_tools_prepare_mission(void);
void gp_debug_tools_frontend_action(unsigned row);
void gp_debug_tools_reset(void);
/* The option gates the selector UI only; original save/progression is separate. */
void gp_debug_tools_level_selection_configure(int enabled);
int gp_debug_tools_level_selection_enabled(void);
int gp_debug_tools_page(void);
unsigned gp_debug_tools_row(void);
int gp_debug_tools_value(unsigned row);
unsigned gp_debug_tools_level_id(unsigned row);
int gp_debug_tools_preview(void);
unsigned gp_debug_tools_selected_level(void);
int gp_debug_tools_frontend_visible(void);
const char *gp_debug_tools_weapon(unsigned row);
/* Called by the frame owner, never from the input callback. */
int gp_debug_tools_draw(int width,int height,int game);
#endif
