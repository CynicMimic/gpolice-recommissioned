#ifndef GP_GAMEPLAY_MENU_H
#define GP_GAMEPLAY_MENU_H
#include "config.h"
#include <stdint.h>

void gp_gameplay_menu_configure(const char *path, const GPConfig *config);
void gp_gameplay_menu_draw(int width, int height);
int gp_gameplay_menu_activate(unsigned row);
void gp_gameplay_toggle(void);
int gp_gameplay_enabled(void);
int gp_gameplay_failed(void);
extern uint32_t gp_gameplay_menu_bounds;
#endif
