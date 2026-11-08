#ifndef GP_GRAPHICS_MENU_H
#define GP_GRAPHICS_MENU_H
#include "config.h"
typedef int (*GPGraphicsApply)(const GPConfig *,char *,size_t);
void gp_graphics_menu_configure(const char *path,const GPConfig *config,const char *font_path,const char *heading_path,GPGraphicsApply apply);
/* Native graphics callback: 0 original path, 1 drawing, 2 close via OEM cleanup. */
int gp_graphics_menu_tick(void);
int gp_graphics_menu_active(void);
int gp_graphics_menu_draw(int width,int height);
void gp_graphics_menu_present(void); /* GL owner, after completed presentation */
void gp_graphics_menu_close(void);
void gp_graphics_menu_config_loaded(void);
void gp_graphics_menu_project(const GPConfig *config);
void gp_graphics_menu_accept_external(const GPConfig *config);
/* Resolve Desktop / failed saved mode before opening the window. */
void gp_graphics_display_open(GPConfig *config);
void gp_graphics_display_startup(GPConfig *config);
#endif
