#ifndef GP_MOUSE_MENU_H
#define GP_MOUSE_MENU_H
#include "config.h"
typedef void (*GPMouseMenuApply)(const GPConfig *accepted,void *context);
/* No borrowed config/path pointer is retained. Callback runs under the machine
 * lock on successful OK; reload only controls, not camera/mission state. */
void gp_mouse_menu_configure(const char *path,const GPConfig *config,GPMouseMenuApply apply,void *context);
int gp_mouse_menu_available(void);
/* The selected pad owns menu focus until real mouse activity. */
int gp_menu_uses_gamepad(void);
/* The original sample is already consumed. Do not lose real pointer activity
 * between the OEM's 100ms activity checks while this editor owns the session. */
void gp_mouse_menu_native_pointer(int enabled);
int gp_mouse_menu_pointer_activity(int dx,int dy,unsigned button_edge);
void gp_mouse_menu_controller_before(void);
void gp_mouse_menu_controller_after(void);
void gp_mouse_menu_settings_before(void);
void gp_mouse_menu_settings_after(void);
void gp_mouse_menu_commit(void);
int gp_mouse_menu_defaults(void);
void gp_mouse_menu_save(void);
const char *gp_mouse_menu_error(void);
#endif
