#define _DEFAULT_SOURCE 1
#define _POSIX_C_SOURCE 200809L
/* Drive the actual page with deterministic host input; no production test hooks. */
#include "../src/graphics_menu.c"
#include <assert.h>
#include <unistd.h>
#include "private_arena.h"
ptrdiff_t g_mem_base;
static uint8_t keys[256];static unsigned held_mouse,applied;static int mx,my,focused=1;
static int preview_active,subtitle_updates;
static GPConfig last_subtitles;
void gp_gameplay_toggle(void){assert(0 && "Unexpected civilian collision change");}
int gp_gameplay_enabled(void){return 1;}
int s2_available(void){return 1;}
void s2_preview(int active){preview_active=active;}
void gp_subtitle_pc_configure(const GPConfig *config){last_subtitles=*config;++subtitle_updates;}
/* The window. Built with GP_REAL_WINDOW it is SDL's own, and only the window checks run. */
static int host_fullscreen;
const char *hle_screen_settings(int *bars,int *fullscreen){(void)bars;*fullscreen=host_fullscreen;return "sharp";}
void (*hle_screen_settings_hook)(const char *,int,int);
void hle_screen_fullscreen(int on){
 host_fullscreen=on;SDL_SetWindowFullscreen(gp_render_window(),on?SDL_WINDOW_FULLSCREEN_DESKTOP:0);
 if(hle_screen_settings_hook)hle_screen_settings_hook("sharp",0,on);
}
#ifdef GP_REAL_WINDOW
static SDL_Window *real_window;
void *gp_render_window(void){return real_window;}
#else
/* SDL's rules: a maximised or fullscreen window keeps its own place underneath,
 * resizing a maximised one leaves it marked maximised, and maximising it again does nothing. */
static struct {SDL_Rect normal,shown;Uint32 flags;} fake={{40,30,640,480},{40,30,640,480},0};
static const SDL_Rect fake_desktop={0,0,1920,1080};
Uint32 SDL_GetWindowFlags(SDL_Window *w){(void)w;return fake.flags;}
int SDL_GetWindowDisplayIndex(SDL_Window *w){(void)w;return 0;}
void *SDL_GetWindowData(SDL_Window *w,const char *name){(void)w;(void)name;return &fixed_picture;}
void SDL_GetWindowPosition(SDL_Window *w,int *x,int *y){(void)w;*x=fake.shown.x;*y=fake.shown.y;}
void SDL_GetWindowSize(SDL_Window *w,int *x,int *y){(void)w;*x=fake.shown.w;*y=fake.shown.h;}
static void fake_show(void){fake.shown=fake.flags&(SDL_WINDOW_FULLSCREEN|SDL_WINDOW_MAXIMIZED)?fake_desktop:fake.normal;}
void SDL_SetWindowSize(SDL_Window *w,int x,int y){(void)w;
 if(fake.flags&SDL_WINDOW_MAXIMIZED&&!(fake.flags&SDL_WINDOW_FULLSCREEN)){fake.shown.w=x;fake.shown.h=y;return;}
 fake.normal.w=x;fake.normal.h=y;fake_show();}
void SDL_SetWindowPosition(SDL_Window *w,int x,int y){(void)w;
 if(SDL_WINDOWPOS_ISCENTERED(x))x=(fake_desktop.w-fake.normal.w)/2;
 if(SDL_WINDOWPOS_ISCENTERED(y))y=(fake_desktop.h-fake.normal.h)/2;
 fake.normal.x=x;fake.normal.y=y;fake_show();}
int SDL_GetWindowBordersSize(SDL_Window *w,int *t,int *l,int *b,int *r){(void)w;(void)t;(void)l;(void)b;(void)r;return -1;}
void SDL_RestoreWindow(SDL_Window *w){(void)w;if(!(fake.flags&SDL_WINDOW_MAXIMIZED))return;fake.flags&=~SDL_WINDOW_MAXIMIZED;fake_show();}
void SDL_MaximizeWindow(SDL_Window *w){(void)w;if(fake.flags&SDL_WINDOW_MAXIMIZED)return;fake.flags|=SDL_WINDOW_MAXIMIZED;fake_show();}
int SDL_SetWindowFullscreen(SDL_Window *w,Uint32 flags){(void)w;fake.flags=(fake.flags&~SDL_WINDOW_FULLSCREEN_DESKTOP)|flags;fake_show();return 0;}
void *gp_render_window(void){return (SDL_Window *)1;}
#endif
int gp_render_is_legacy(void){return 0;}
int gp_render_msaa_supported(int samples){return samples==2||samples==4;}
float gp_render_max_anisotropy(void){return 4;}
int gp_render_scene_shaders(void){return 1;}
int gp_render_atmosphere_shaders(void){return 1;}
SDL_Window *SDL_GetKeyboardFocus(void){return focused?(SDL_Window *)1:NULL;}
SDL_Window *SDL_GetMouseFocus(void){return focused?(SDL_Window *)1:NULL;}
Uint32 SDL_GetMouseState(int *x,int *y){if(x)*x=mx;if(y)*y=my;return held_mouse;}
#ifndef GP_REAL_WINDOW
void SDL_GL_GetDrawableSize(SDL_Window *w,int *x,int *y){SDL_GetWindowSize(w,x,y);}
#endif
int gp_render_crt_map_pointer(int x,int y,int *gx,int *gy){*gx=x;*gy=y;return 1;}
int gp_render_get_info(gp_render_info *info){(void)info;return 0;}
void gp_render_menu_controls(int active){(void)active;}
void gp_native_engine_menu_cursor(uint32_t handle){(void)handle;}
int gp_menu_uses_gamepad(void){return 0;}
void gp_input_menu_pointer(int active){(void)active;}
void gp_input_discard_menu_events(void){}
void gp_input_snapshot(uint8_t out[256],unsigned *buttons,int *focus,unsigned *generation){memcpy(out,keys,256);*buttons=held_mouse;*focus=focused;*generation=1;}
static int apply(const GPConfig *config,char *error,size_t size){(void)config;if(size)*error=0;applied++;return 1;}
static void init_page(void){
 memset(&s,0,sizeof s);memset(keys,0,sizeof keys);held_mouse=0;focused=1;mx=0;my=0;
 gp_config_defaults(&s.candidate);set(&s.candidate,"Native","ConfigVersion","2");gp_graphics_preset(&s.candidate,2);
 /* Remastered, so the Blur Intensity slider is live in the row checks. */
 set(&s.candidate,"Graphics","BlurMode","remastered");
 s.opening_fullscreen=gp_config_int(&s.candidate,"Display","Fullscreen");
 s.opened=s.preview=s.accepted=s.candidate;s.apply=apply;
 s.ready=s.active=s.seen=s.focus=1;s.generation=1;s.first=0;s.hover=-1;
 s.desktop_w=640;s.desktop_h=480;s.mode_count=2;s.modes[0][0]=640;s.modes[0][1]=480;s.modes[1][0]=800;s.modes[1][1]=600;
}
static int mouse(int x,int y,int down){mx=(int)lround(x*640./GP_PAGE_W);my=(int)lround(y*480./GP_PAGE_H);MEM32(0x5052ec)=mx-16;MEM32(0x5052f0)=my-16;held_mouse=down?SDL_BUTTON_LMASK:0;return gp_graphics_menu_tick();}
static void click(int x,int y){assert(mouse(x,y,0)==1);mouse(x,y,1);if(s.active)mouse(x,y,0);else held_mouse=0;}
static void reveal(int row){s.first=row_index(row);if(s.first>LAST_FIRST)s.first=LAST_FIRST;}
static int y_of(int row){return (int)row_y(row)+4;}
static void press(unsigned key) {
    keys[key]=0x80;
    gp_graphics_menu_tick();
    keys[key]=0;
    if (s.active) gp_graphics_menu_tick();
}
static void test_subtitles(void) {
    /* Open an old INI, drive the actual Game Setup tick with fresh presses,
     * then check a concurrent edit and the immediate-save Back behaviour. */
    char path[4096],error[256];
    const char *temp=getenv("TMPDIR");
    int n=snprintf(path,sizeof path,"%s/gp-subtitle-menu-XXXXXX",temp?temp:".");
    assert(n>0 && (size_t)n<sizeof path);
    int fd=mkstemp(path);assert(fd>=0);
    FILE *ini=fdopen(fd,"w");assert(ini);
    fputs("[Native]\nConfigVersion=2\n[Gameplay]\nCivilianShipCollisions=true\n",ini);
    assert(!fclose(ini));
    init_page();
    snprintf(s.path,sizeof s.path,"%s",path);
    s.active=0;
    gp_graphics_game_page_next();
    gp_graphics_menu_tick();
    assert(s.gameplay && preview_active && subtitle_updates==1);
    assert(!game_index(GAME_SPEECH) && game_index(GAME_SIZE)==1);
    assert(game_index(GAME_BACKING)==2 && game_index(GAME_NAMES)==1);
    press(0xd0); press(0xcd);
    assert(s.row==GAME_SPEECH && gp_config_int(&last_subtitles,"Subtitles","Enabled"));
    press(0xd0); press(0x1c);
    assert(game_index(GAME_SIZE)==2);
    click(273,game_y[GAME_BACKING]+4);
    assert(game_index(GAME_BACKING)==1);
    click(425,game_y[GAME_NAMES]+4);
    assert(!game_index(GAME_NAMES) && subtitle_updates==5);
    GPConfig saved;
    assert(!gp_config_read(&saved,path,error,sizeof error));
    assert(gp_config_int(&saved,"Subtitles","Enabled"));
    assert(!strcmp(gp_config_string(&saved,"Subtitles","Size"),"large"));
    assert(gp_config_int(&saved,"Subtitles","Background")==50);
    assert(!gp_config_int(&saved,"Subtitles","Speakers"));
    assert(gp_config_int(&saved,"Gameplay","CivilianShipCollisions")==1);
    GPConfigChange external={"Subtitles","Size","small"};
    GPConfig edited;
    assert(!gp_config_store(path,&saved,&external,1,&edited,error,sizeof error));
    click(273,game_y[GAME_SIZE]+4);
    assert(*s.message && subtitle_updates==5 && game_index(GAME_SIZE)==2);
    press(1);assert(!s.active && !preview_active);
    assert(!gp_config_read(&saved,path,error,sizeof error));
    assert(!strcmp(gp_config_string(&saved,"Subtitles","Size"),"small"));
    assert(!unlink(path));
}
/* Rejecting a display change puts the window back: its place, its size, and
 * whether it was maximised or fullscreen (docs/GRAPHICS-MENU.md#reject-display). */
static void settle(void){
#ifdef GP_REAL_WINDOW
 for(int i=0;i<30;i++){SDL_PumpEvents();SDL_Delay(10);}
#endif
}
typedef struct {SDL_Rect at;Uint32 state;} place;
static place where(void){
 place p;SDL_Window *w=gp_render_window();settle();
 SDL_GetWindowPosition(w,&p.at.x,&p.at.y);SDL_GetWindowSize(w,&p.at.w,&p.at.h);
 p.state=SDL_GetWindowFlags(w)&(SDL_WINDOW_FULLSCREEN_DESKTOP|SDL_WINDOW_MAXIMIZED);return p;
}
static int same(const char *what,place a,place b){
 if(!memcmp(&a,&b,sizeof a))return 1;
 fprintf(stderr,"%s: was %d,%d %dx%d state %x, now %d,%d %dx%d state %x\n",what,
  a.at.x,a.at.y,a.at.w,a.at.h,a.state,b.at.x,b.at.y,b.at.w,b.at.h,b.state);return 0;
}
static int test_reject_display(void){
 static const char *const starts[]={"window","maximised","fullscreen"};
 SDL_Window *w=gp_render_window();int bad=0,cases=0;
 hle_screen_settings_hook=host_display_changed;
 for(int start=0;start<3;start++)for(int fixed=0;fixed<2;fixed++)for(int to_full=0;to_full<2;to_full++){
  char what[96];snprintf(what,sizeof what,"%s%s, rejected %s",starts[start],fixed?" with a fixed picture":"",to_full?"fullscreen":"window");
  init_page();
  /* An ordinary window first, moved and resized by hand. */
  fixed_picture=(SDL_Point){0,0};was_fullscreen=0;
  if(host_fullscreen)hle_screen_fullscreen(0);
  settle();SDL_RestoreWindow(w);settle();SDL_SetWindowSize(w,700,520);SDL_SetWindowPosition(w,137,91);
  place under=where();
  if(fixed)fixed_picture=(SDL_Point){640,480};
  /* Some window managers shift a window by its frame each time it leaves fullscreen,
   * by F11 too. Measure that shift, and allow for it once for each exit. */
  if(start==2){
   hle_screen_fullscreen(1);settle();hle_screen_fullscreen(0);place left=where();
   SDL_SetWindowSize(w,under.at.w,under.at.h);SDL_SetWindowPosition(w,under.at.x,under.at.y);settle();
   if(!to_full){left.at.x+=left.at.x-under.at.x;left.at.y+=left.at.y-under.at.y;}
   under=left;
  }
  if(start==1){SDL_MaximizeWindow(w);settle();}
  if(start==2)hle_screen_fullscreen(1);
  const place before=where();
  if(start==1&&!(before.state&SDL_WINDOW_MAXIMIZED)){fprintf(stderr,"%s: the window manager did not maximise\n",what);return -1;}
  set(&s.candidate,"Display","ResolutionMode","fixed");set(&s.candidate,"Display","Width","800");set(&s.candidate,"Display","Height","600");
  set(&s.candidate,"Display","Fullscreen",to_full?"true":"false");
  const int shown=preview_display();settle();
#ifndef GP_REAL_WINDOW
  assert(shown);
#endif
  (void)shown;restore_display();cases++;
  if(!same(what,before,where())){bad++;continue;}
  /* What lies under a maximised or fullscreen window must be unchanged too. */
  if(start==1)SDL_RestoreWindow(w);
  if(start==2)hle_screen_fullscreen(0);
  strcat(what,", underneath");bad+=!same(what,under,where());
 }
 hle_screen_settings_hook=NULL;
 printf("rejected display changes: %d of %d put the window back\n",cases-bad,cases);return bad;
}
#ifdef GP_REAL_WINDOW
int main(void){
 if(SDL_Init(SDL_INIT_VIDEO)){printf("SKIP no display: %s\n",SDL_GetError());return 77;}
 real_window=SDL_CreateWindow("Private window fixture",40,30,640,480,SDL_WINDOW_RESIZABLE);assert(real_window);
 const int bad=test_reject_display();SDL_DestroyWindow(real_window);SDL_Quit();
 if(bad<0){puts("SKIP no window manager");return 77;}
 return bad!=0;
}
#else
int main(void){
 assert(!test_reject_display());
 fake.flags=0;fake.normal=(SDL_Rect){40,30,640,480};fake_show();
 gp_test_arena_begin(0x600000);
 test_subtitles();
 for(int row=0;row<GP_GRAPHICS_COUNT;row++){
  init_page();reveal(row);int y=y_of(row);GPConfig before=s.candidate;
  assert(mouse(100,y,0)==1&&s.hover==row&&highlighted(row));
  click(100,y);click(418,y);assert(!memcmp(&before,&s.candidate,sizeof before));
  int direction=can_change(row,1)?1:-1;
  click(direction>0?442:239,y);assert(memcmp(&before,&s.candidate,sizeof before));
  for(int dir=-1;dir<=1;dir+=2){int steps=0;while(can_change(row,dir)){click(dir>0?442:239,y);assert(++steps<150);}
   before=s.candidate;click(dir>0?442:239,y);assert(!memcmp(&before,&s.candidate,sizeof before));}
 }
 /* Drag all numeric sliders to both ends; dragging stays owned by the row. */
 for(int row=0;row<GP_GRAPHICS_COUNT;row++)if(gp_graphics_options[row].high){
  init_page();reveal(row);int y=y_of(row);const GPGraphicsOption *o=&gp_graphics_options[row];
  mouse((int)slider_left,y,0);mouse((int)slider_left,y,1);
  assert(gp_config_int(&s.candidate,o->section,o->key)==o->low);
  mouse(500,y-20,1);assert(gp_config_int(&s.candidate,o->section,o->key)==o->high);
  mouse(30,y+50,1);assert(gp_config_int(&s.candidate,o->section,o->key)==o->low);
  mouse(400,y,0);GPConfig before=s.candidate;mouse(420,y,0);assert(!memcmp(&before,&s.candidate,sizeof before));
 }
 init_page();mouse(310,y_of(GP_GRAPHICS_FOV),1);focused=0;gp_graphics_menu_tick();assert(!s.slider);
 init_page();set(&s.candidate,"Bloom","Enabled","false");reveal(GP_GRAPHICS_BLOOM_STRENGTH);GPConfig before=s.candidate;
 click(310,y_of(GP_GRAPHICS_BLOOM_STRENGTH));click(442,y_of(GP_GRAPHICS_BLOOM_STRENGTH));assert(!memcmp(&before,&s.candidate,sizeof before));
 init_page();reveal(GP_GRAPHICS_VIEW);click(442,y_of(GP_GRAPHICS_VIEW));
 assert(!strcmp(gp_config_string(&s.candidate,"Camera","ViewDepth"),"furthest"));
 gp_graphics_menu_project(&s.candidate);assert(MEM8(0x504fde)==4);
 set(&s.candidate,"Camera","UnlockedDrawDistance","true");before=s.candidate;
 click(239,y_of(GP_GRAPHICS_VIEW));assert(!memcmp(&before,&s.candidate,sizeof before));
 /* Blur Off greys Blur Intensity out: neither its slider nor its arrows act. */
 init_page();set(&s.candidate,"Graphics","BlurMode","off");reveal(GP_GRAPHICS_BLUR_INTENSITY);before=s.candidate;
 click(310,y_of(GP_GRAPHICS_BLUR_INTENSITY));click(239,y_of(GP_GRAPHICS_BLUR_INTENSITY));assert(!memcmp(&before,&s.candidate,sizeof before));
 init_page();assert(mouse(466,208,0)==1);click(466,208);assert(s.first==LAST_FIRST);mouse(466,208,0);assert(s.first==LAST_FIRST);
 init_page();assert(mouse(411,228,0)==1&&highlighted(OK_ROW));assert(mouse(77,228,0)==1&&highlighted(CANCEL_ROW));
 assert(mouse(77,228,1)==2&&!s.active);assert(!applied);
 init_page();char path[4096];const char *private_temp=getenv("TMPDIR");int temporary_n=snprintf(path,sizeof path,"%s/gp-graphics-menu-input-XXXXXX",private_temp?private_temp:".");assert(temporary_n>0&&(size_t)temporary_n<sizeof path);char error[512];int fd=mkstemp(path);assert(fd>=0);close(fd);unlink(path);
 assert(gp_graphics_first_run(path,&s.opened,error,sizeof error));s.accepted=s.candidate=s.opened;snprintf(s.path,sizeof s.path,"%s",path);
 click(442,y_of(GP_GRAPHICS_BLUR));
 click(442,y_of(GP_GRAPHICS_VSYNC));assert(gp_config_int(&s.candidate,"Graphics","VSync"));
 reveal(GP_GRAPHICS_VIEW);click(442,y_of(GP_GRAPHICS_VIEW));
 click(411,228);assert(s.request==1&&s.active);gp_graphics_menu_present();assert(applied==1&&s.active&&s.closing);
 assert(gp_graphics_menu_tick()==2&&!s.active);GPConfig saved;assert(!gp_config_read(&saved,path,error,sizeof error));assert(!strcmp(gp_config_string(&saved,"Camera","ViewDepth"),"furthest"));assert(!strcmp(gp_config_string(&saved,"Graphics","VSyncMode"),"on"));assert(!strcmp(gp_config_string(&saved,"Graphics","BlurMode"),"remastered"));unlink(path);
 init_page();s.release=1;mouse(443,44,1);assert(!s.request&&gp_graphics_identify(&s.candidate)==2);mouse(443,44,0);click(443,44);assert(gp_graphics_identify(&s.candidate)==3);
 init_page();s.confirmation=1;s.deadline=SDL_GetTicks()+15000;click(415,226);assert(s.request==0);
 init_page();s.confirmation=1;s.deadline=SDL_GetTicks()+15000;click(323,169);assert(s.request==2);
 init_page();s.confirmation=1;s.deadline=SDL_GetTicks()+15000;click(148,169);assert(s.request==3);
 init_page();s.confirmation=1;s.deadline=SDL_GetTicks()+15000;focused=0;gp_graphics_menu_tick();assert(s.request==3);
 gp_test_arena_end(0x600000);puts("graphics menu: hover, arrow-only changes, Furthest and the Unlocked override, bounds, scroll, one-click save/cancel, release gate and display confirmation passed");return 0;
}
#endif

#ifdef _WIN32
/* COFF retains these public draw paths; this CPU input test must never render. */
int gp_render_draw(gp_render_class c,uint32_t tex,const gp_render_vertex *v,size_t n,const uint32_t *ix,size_t ni){abort();}
uint32_t gp_render_texture_rgba(int w,int h,const uint8_t *p,size_t n,int sample){abort();}
int gp_render_texture_release(uint32_t t){abort();}
int gp_native_engine_sprite_draw(uint32_t handle,const gp_engine_sprite *sprite){abort();}
uint32_t gp_frontend_settings_backdrop(void){abort();}
int gp_gameplay_failed(void){return 0;}
#endif
