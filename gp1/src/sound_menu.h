#ifndef GP_SOUND_MENU_H
#define GP_SOUND_MENU_H
#include "config.h"
#include <stdint.h>

/* Keep OEM indices 0..5 for sound settings, 6 for Cancel and 7 for OK. */
enum { GP_SOUND_SCANNER_ROW = 8, GP_SOUND_REMASTER_ROW = 9,
       GP_SOUND_LABEL_X = 170, GP_SOUND_VALUE_SHIFT = 18,
       GP_SOUND_FOOTER_Y = 390, GP_SOUND_OK_X = 450 };
void gp_sound_menu_configure(const char *path, const GPConfig *config);
void gp_sound_menu_open(void);
int gp_sound_menu_accept(void);
void gp_sound_menu_toggle(unsigned row);
unsigned gp_sound_menu_hit(int arrows);
void gp_sound_menu_panel(void);
void gp_sound_menu_overlay(int width,int height);
void gp_sound_menu_draw(int x, int y);
#endif
