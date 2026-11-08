#ifndef GP_CONTROL_MENU_H
#define GP_CONTROL_MENU_H
#include "mouse_menu.h"
void gp_control_menu_configure(const char *path,GPMouseMenuApply apply);
int gp_control_menu_active(void);
int gp_control_menu_tick(void);
int gp_control_menu_draw(int width,int height);
void gp_control_menu_close(void);
#endif
