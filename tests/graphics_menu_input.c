#define _POSIX_C_SOURCE 200809L
/* Drive the actual page with deterministic host input; no production test hooks. */
#include "../src/graphics_menu.c"
#include <assert.h>
#include <unistd.h>
ptrdiff_t g_mem_base;
static uint8_t keys[256];static unsigned held_mouse,applied;static int mx,my,focused=1;
void *gp_render_window(void){return (SDL_Window *)1;}
SDL_Window *SDL_GetKeyboardFocus(void){return focused?(SDL_Window *)1:NULL;}
SDL_Window *SDL_GetMouseFocus(void){return focused?(SDL_Window *)1:NULL;}
Uint32 SDL_GetMouseState(int *x,int *y){if(x)*x=mx;if(y)*y=my;return held_mouse;}
void SDL_GetWindowSize(SDL_Window *w,int *x,int *y){(void)w;*x=640;*y=480;}
void SDL_GL_GetDrawableSize(SDL_Window *w,int *x,int *y){SDL_GetWindowSize(w,x,y);}
int gp_render_crt_map_pointer(int x,int y,int *gx,int *gy){*gx=x;*gy=y;return 1;}
int gp_render_get_info(gp_render_info *info){(void)info;return 0;}
void gp_render_menu_controls(int active){(void)active;}
void gp_native_engine_menu_cursor(uint32_t handle){(void)handle;}
void gp_input_menu_pointer(int active){(void)active;}
void gp_input_discard_menu_events(void){}
void gp_input_snapshot(uint8_t out[256],unsigned *buttons,int *focus,unsigned *generation){memcpy(out,keys,256);*buttons=held_mouse;*focus=focused;*generation=1;}
static int apply(const GPConfig *config,char *error,size_t size){(void)config;if(size)*error=0;applied++;return 1;}
static void init_page(void){
 memset(&s,0,sizeof s);memset(keys,0,sizeof keys);held_mouse=0;focused=1;mx=0;my=0;
 gp_config_defaults(&s.candidate);set(&s.candidate,"Native","ConfigVersion","2");gp_graphics_preset(&s.candidate,2);
 s.opened=s.preview=s.accepted=s.candidate;s.apply=apply;
 s.ready=s.active=s.seen=s.focus=1;s.generation=1;s.first=1;s.hover=-1;
 s.desktop_w=640;s.desktop_h=480;s.mode_count=2;s.modes[0][0]=640;s.modes[0][1]=480;s.modes[1][0]=800;s.modes[1][1]=600;
}
static int mouse(int x,int y,int down){mx=x;my=y;MEM32(0x5052ec)=x-16;MEM32(0x5052f0)=y-16;held_mouse=down?SDL_BUTTON_LMASK:0;return gp_graphics_menu_tick();}
static void click(int x,int y){assert(mouse(x,y,0)==1);mouse(x,y,1);if(s.active)mouse(x,y,0);else held_mouse=0;}
static void reveal(int row){s.first=row?row:1;if(s.first>LAST_FIRST)s.first=LAST_FIRST;}
static int y_of(int row){return row?(int)row_y(row)+12:120;}
int main(void){
 g_mem_base=(ptrdiff_t)(uintptr_t)calloc(1,0x600000);assert(g_mem_base);
 for(int row=0;row<GP_GRAPHICS_COUNT;row++){
  init_page();reveal(row);int y=y_of(row);GPConfig before=s.candidate;
  assert(mouse(100,y,0)==1&&s.hover==row&&highlighted(row));
  click(100,y);click(475,y);assert(!memcmp(&before,&s.candidate,sizeof before));
  int direction=can_change(row,1)?1:-1;
  click(direction>0?512:312,y);assert(memcmp(&before,&s.candidate,sizeof before));
  for(int dir=-1;dir<=1;dir+=2){int steps=0;while(can_change(row,dir)){click(dir>0?512:312,y);assert(++steps<150);}
   before=s.candidate;click(dir>0?512:312,y);assert(!memcmp(&before,&s.candidate,sizeof before));}
 }
 /* Drag all numeric sliders to both ends; dragging stays owned by the row. */
 for(int row=0;row<GP_GRAPHICS_COUNT;row++)if(gp_graphics_options[row].high){
  init_page();reveal(row);int y=y_of(row);const GPGraphicsOption *o=&gp_graphics_options[row];
  mouse((int)slider_left,y,0);mouse((int)slider_left,y,1);
  assert(gp_config_int(&s.candidate,o->section,o->key)==o->low);
  mouse(600,y-50,1);assert(gp_config_int(&s.candidate,o->section,o->key)==o->high);
  mouse(30,y+50,1);assert(gp_config_int(&s.candidate,o->section,o->key)==o->low);
  mouse(400,y,0);GPConfig before=s.candidate;mouse(420,y,0);assert(!memcmp(&before,&s.candidate,sizeof before));
 }
 init_page();mouse(380,y_of(GP_GRAPHICS_FOV),1);focused=0;gp_graphics_menu_tick();assert(!s.slider);
 init_page();set(&s.candidate,"Bloom","Enabled","false");reveal(GP_GRAPHICS_BLOOM_STRENGTH);GPConfig before=s.candidate;
 click(380,y_of(GP_GRAPHICS_BLOOM_STRENGTH));click(512,y_of(GP_GRAPHICS_BLOOM_STRENGTH));assert(!memcmp(&before,&s.candidate,sizeof before));
 init_page();assert(mouse(533,418,0)==1);click(533,418);assert(s.first==LAST_FIRST);mouse(533,418,0);assert(s.first==LAST_FIRST);
 init_page();assert(mouse(510,445,0)==1&&highlighted(OK_ROW));assert(mouse(110,445,0)==1&&highlighted(CANCEL_ROW));
 assert(mouse(110,445,1)==2&&!s.active);assert(!applied);
 init_page();char path[]="/tmp/gp-graphics-menu-input-XXXXXX",error[512];int fd=mkstemp(path);assert(fd>=0);close(fd);unlink(path);
 assert(gp_graphics_first_run(path,&s.opened,error,sizeof error));s.accepted=s.candidate=s.opened;snprintf(s.path,sizeof s.path,"%s",path);
 click(512,y_of(GP_GRAPHICS_VSYNC));assert(gp_config_int(&s.candidate,"Graphics","VSync"));
 click(510,445);assert(s.request==1&&s.active);gp_graphics_menu_present();assert(applied==1&&s.active&&s.closing);
 assert(gp_graphics_menu_tick()==2&&!s.active);GPConfig saved;assert(!gp_config_read(&saved,path,error,sizeof error));assert(!strcmp(gp_config_string(&saved,"Graphics","VSyncMode"),"on"));unlink(path);
 init_page();s.release=1;mouse(512,120,1);assert(!s.request&&gp_graphics_identify(&s.candidate)==2);mouse(512,120,0);click(512,120);assert(gp_graphics_identify(&s.candidate)==3);
 init_page();s.confirmation=1;s.deadline=SDL_GetTicks()+15000;click(510,445);assert(s.request==2);
 init_page();s.confirmation=1;s.deadline=SDL_GetTicks()+15000;click(110,445);assert(s.request==3);
 init_page();s.confirmation=1;s.deadline=SDL_GetTicks()+15000;focused=0;gp_graphics_menu_tick();assert(s.request==3);
 free((void *)(uintptr_t)g_mem_base);puts("graphics menu: hover, arrow-only changes, bounds, scroll, one-click save/cancel, release gate and display confirmation passed");return 0;
}
