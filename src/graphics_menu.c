#include "graphics_menu.h"
#include "settings_ui.h"
#include "graphics_settings.h"
#include "input_host.h"
#include "win32hle.h"
#include "render/native_render.h"
#include "render/engine_geometry.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <limits.h>

/* UI state belongs to the native page, never to the overlapping OEM row bytes.
 * Candidate edits do not touch the renderer or guest configuration. */
static struct {
 int ready,active,closing,release,row,first,drag,slider,request,confirmation,focus,seen,hover,pointer_mode,pointer_inside;
 float pointer_x,pointer_y;
 int mode_count,modes[128][2],desktop_w,desktop_h;
 unsigned generation,previous_buttons,deadline;
 uint8_t previous[256];
 SDL_SpinLock input_lock;int wheel;
 char path[PATH_MAX],font[PATH_MAX],heading[PATH_MAX],message[512];
 GPConfig accepted,opened,candidate,preview;
 GPGraphicsApply apply;
 SDL_DisplayMode old_mode;int old_w,old_h;Uint32 old_flags;
} s;
typedef struct {uint32_t texture;float advance[96];int cell_w,cell_h;} font_atlas;
static font_atlas fonts[2];
enum {VISIBLE_ROWS=9, CANCEL_ROW=GP_GRAPHICS_COUNT, OK_ROW=GP_GRAPHICS_COUNT+1,
 LAST_FIRST=GP_GRAPHICS_COUNT-VISIBLE_ROWS, ROW_HEIGHT=24, TRACK_TOP=170, TRACK_HEIGHT=250};
enum {SLIDER_WIDTH=100};
static const float slider_left=331.5f,slider_value_centre=469.5f;
static float row_y(int row){
 float y=TRACK_TOP+(row-s.first)*ROW_HEIGHT;
 if(s.first<GP_GRAPHICS_VIEW&&row>=GP_GRAPHICS_VIEW)y+=32;
 if(s.first<GP_GRAPHICS_HUD&&row>=GP_GRAPHICS_HUD)y+=32;
 return y;
}
static int hit_row(float x,float y){
 if(x<96||x>=524)return -1;
 if(y>=106&&y<132)return GP_GRAPHICS_PRESET;
 if(y>=432&&y<459){if(x<220)return CANCEL_ROW;if(x>=440)return OK_ROW;}
 for(int row=s.first;row<s.first+VISIBLE_ROWS;row++)if(y>=row_y(row)&&y<row_y(row)+ROW_HEIGHT)return row;
 return -1;
}
static int highlighted(int row){return row==(s.pointer_mode?s.hover:s.row);}
static void set(GPConfig *c,const char *section,const char *key,const char *value){gp_config_set(c,section,key,value,NULL,0);}
static int index_of(const char *value,const char *const *list,int n){for(int i=0;i<n;i++)if(!strcmp(value,list[i]))return i;return 0;}
void gp_graphics_menu_project(const GPConfig *c){
 if(!c||gp_config_int(c,"Native","ConfigVersion")<2)return;
 const char *const views[]={"near","mid","far","very-far","further"};
 const char *const traffic[]={"low","medium","high"};const char *const animation[]={"low","normal","high","extreme"};
 int view=index_of(gp_config_string(c,"Camera","ViewDepth"),views,5)+1;if(view>4)view=4;
 MEM8(0x504fd8)=0; /* Legacy renderer filtering is never the native sampler. */
 MEM8(0x504fd9)=gp_config_int(c,"Graphics","Lensflare");
 MEM8(0x504fdc)=strcmp(gp_config_string(c,"Graphics","Haze"),"off")!=0;
 MEM8(0x504fdd)=2+index_of(gp_config_string(c,"Graphics","TrafficDensity"),traffic,3);
 MEM8(0x504fde)=view;MEM8(0x504fdf)=10+gp_config_int(c,"Graphics","GammaCorrection");
 MEM8(0x504fe0)=0;MEM8(0x504fe1)=index_of(gp_config_string(c,"Graphics","AnimatedTextures"),animation,4);
}
void gp_graphics_menu_config_loaded(void){if(s.ready){gp_graphics_menu_project(&s.accepted);fprintf(stderr,"[graphics-menu] INI projected after original profile load\n");}}
void gp_graphics_menu_accept_external(const GPConfig *c){if(c)s.accepted=*c;}
static void modes(void){
 SDL_Window *win=gp_render_window();int display=win?SDL_GetWindowDisplayIndex(win):0;if(display<0)display=0;
 SDL_DisplayMode desktop={0};if(!SDL_GetDesktopDisplayMode(display,&desktop)){s.desktop_w=desktop.w;s.desktop_h=desktop.h;}
 if(s.desktop_w<640||s.desktop_h<480){s.desktop_w=1280;s.desktop_h=960;}
 s.mode_count=0;int n=SDL_GetNumDisplayModes(display);
 for(int i=0;i<n&&s.mode_count<128;i++){SDL_DisplayMode m;if(SDL_GetDisplayMode(display,i,&m)||m.w<640||m.h<480||m.w>8192||m.h>8192)continue;
  int duplicate=0;for(int j=0;j<s.mode_count;j++)if(s.modes[j][0]==m.w&&s.modes[j][1]==m.h)duplicate=1;
  if(!duplicate){s.modes[s.mode_count][0]=m.w;s.modes[s.mode_count++][1]=m.h;}
 }
 /* Deterministic increasing pixel area, then width; refresh rates share a row. */
 for(int i=0;i<s.mode_count;i++)for(int j=i+1;j<s.mode_count;j++)if((long long)s.modes[j][0]*s.modes[j][1]<(long long)s.modes[i][0]*s.modes[i][1]){
  int w=s.modes[i][0],h=s.modes[i][1];s.modes[i][0]=s.modes[j][0];s.modes[i][1]=s.modes[j][1];s.modes[j][0]=w;s.modes[j][1]=h;
 }
}
void gp_graphics_display_startup(GPConfig *c){
 if(gp_config_int(c,"Native","ConfigVersion")<2)return;
 if(!(SDL_WasInit(SDL_INIT_VIDEO)&SDL_INIT_VIDEO)&&SDL_InitSubSystem(SDL_INIT_VIDEO))return;
 modes();int w=gp_config_int(c,"Display","Width"),h=gp_config_int(c,"Display","Height"),found=0;
 for(int i=0;i<s.mode_count;i++)if(s.modes[i][0]==w&&s.modes[i][1]==h)found=1;
 if(!strcmp(gp_config_string(c,"Display","ResolutionMode"),"desktop")||!found){
  char value[32];set(c,"Display","ResolutionMode","desktop");snprintf(value,sizeof value,"%d",s.desktop_w);set(c,"Display","Width",value);snprintf(value,sizeof value,"%d",s.desktop_h);set(c,"Display","Height",value);gp_config_resolve(c);
  fprintf(stderr,"[graphics-menu] Desktop display %dx%d%s\n",s.desktop_w,s.desktop_h,found?"":" (saved mode unavailable or first launch)");
 }
}
void gp_graphics_display_open(GPConfig *c){
 if(gp_config_int(c,"Native","ConfigVersion")<2||!gp_config_int(c,"Display","Fullscreen")||!strcmp(gp_config_string(c,"Display","ResolutionMode"),"desktop"))return;
 SDL_Window *w=gp_render_window();if(!w)return;SDL_DisplayMode want={0},got;want.w=gp_config_int(c,"Display","Width");want.h=gp_config_int(c,"Display","Height");
 int display=SDL_GetWindowDisplayIndex(w);
 if(SDL_GetClosestDisplayMode(display,&want,&got)&&got.w==want.w&&got.h==want.h&&!SDL_SetWindowDisplayMode(w,&got)&&!SDL_SetWindowFullscreen(w,SDL_WINDOW_FULLSCREEN))return;
 set(c,"Display","ResolutionMode","desktop");gp_graphics_display_startup(c);SDL_SetWindowFullscreen(w,SDL_WINDOW_FULLSCREEN_DESKTOP);fprintf(stderr,"[graphics-menu] Saved display mode failed; restored Desktop\n");
}
static int events(void *unused,SDL_Event *e){
 (void)unused;if(!s.active)return 1;SDL_Window *win=gp_render_window();if(!win||SDL_GetKeyboardFocus()!=win)return 1;
 SDL_AtomicLock(&s.input_lock);
 if(e->type==SDL_MOUSEWHEEL&&e->wheel.windowID==SDL_GetWindowID(win))s.wheel+=(e->wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-1:1)*e->wheel.y;
 SDL_AtomicUnlock(&s.input_lock);return 1;
}
void gp_graphics_menu_configure(const char *path,const GPConfig *c,const char *font,const char *heading,GPGraphicsApply apply){
 if(s.ready)SDL_DelEventWatch(events,NULL);memset(&s,0,sizeof s);if(!path||!c||!apply)return;
 snprintf(s.path,sizeof s.path,"%s",path);snprintf(s.font,sizeof s.font,"%s",font);snprintf(s.heading,sizeof s.heading,"%s",heading);
 s.accepted=*c;s.apply=apply;s.ready=1;SDL_AddEventWatch(events,NULL);
}
int gp_graphics_menu_active(void){return s.active;}
static void consume(void){gp_input_discard_menu_events();memset(hle_ptr(0x53bd08),0,256);MEM32(0x505318)=0;}
static void follow_row(void){if(s.row>0&&s.row<GP_GRAPHICS_COUNT){if(s.row<s.first)s.first=s.row;if(s.row>=s.first+VISIBLE_ROWS)s.first=s.row-VISIBLE_ROWS+1;}if(s.first<1)s.first=1;if(s.first>LAST_FIRST)s.first=LAST_FIRST;}
static int resolution_index(void){
 if(!strcmp(gp_config_string(&s.candidate,"Display","ResolutionMode"),"desktop"))return -1;
 int w=gp_config_int(&s.candidate,"Display","Width"),h=gp_config_int(&s.candidate,"Display","Height");
 for(int i=0;i<s.mode_count;i++)if(s.modes[i][0]==w&&s.modes[i][1]==h)return i;
 return -1;
}
static int can_change(int row,int direction){
 if(row==GP_GRAPHICS_RESOLUTION){int at=resolution_index();return direction>0?at<s.mode_count-1:at>=0;}
 return gp_graphics_can_step(&s.candidate,row,direction);
}
static void resolution_step(int direction){
 int at=resolution_index()+(direction>0?1:-1);
 char v[32];set(&s.candidate,"Display","ResolutionMode",at<0?"desktop":"fixed");
 snprintf(v,sizeof v,"%d",at<0?s.desktop_w:s.modes[at][0]);set(&s.candidate,"Display","Width",v);
 snprintf(v,sizeof v,"%d",at<0?s.desktop_h:s.modes[at][1]);set(&s.candidate,"Display","Height",v);gp_config_resolve(&s.candidate);
}
static void change(int direction){if(!can_change(s.row,direction))return;s.message[0]=0;if(s.row==1)resolution_step(direction);else gp_graphics_step(&s.candidate,s.row,direction);}
int gp_settings_pointer(float *x,float *y,unsigned *buttons){
 SDL_Window *w=gp_render_window();if(!w||SDL_GetMouseFocus()!=w)return 0;
 *buttons=SDL_GetMouseState(NULL,NULL);
 /* 42CA08 already accumulated this tick's DI motion, with the same units and
  * bounds as every original menu. Never switch to accelerated desktop pixels. */
 *x=(int32_t)MEM32(0x5052ec)+16;*y=(int32_t)MEM32(0x5052f0)+16;
 return *x>=0&&*x<640&&*y>=0&&*y<480;
}
static void slider_change(int row,float x){
 const GPGraphicsOption *o=&gp_graphics_options[row];
 if(!o->high||gp_graphics_disabled(&s.candidate,row))return;
 float fraction=(x-slider_left)/SLIDER_WIDTH;if(fraction<0)fraction=0;if(fraction>1)fraction=1;
 char value[24];snprintf(value,sizeof value,"%d",o->low+(int)lroundf(fraction*(o->high-o->low)));
 set(&s.candidate,o->section,o->key,value);gp_config_resolve(&s.candidate);s.message[0]=0;
}
static void begin(void){
 s.opened=s.accepted;s.message[0]=0;
 if(gp_config_read(&s.opened,s.path,s.message,sizeof s.message))s.opened=s.accepted;
 s.candidate=s.opened;gp_graphics_upgrade(&s.candidate);s.preview=s.accepted;
 s.active=1;gp_native_engine_menu_cursor(MEM32(0x506404));gp_render_menu_controls(1);gp_input_menu_pointer(1);s.release=1;s.row=0;s.first=1;s.drag=s.slider=0;s.request=s.confirmation=s.closing=0;s.hover=-1;s.pointer_inside=s.pointer_mode=0;s.seen=0;s.previous_buttons=0;modes();
 if(!strcmp(gp_config_string(&s.candidate,"Display","ResolutionMode"),"desktop")){char v[32];snprintf(v,sizeof v,"%d",s.desktop_w);set(&s.candidate,"Display","Width",v);snprintf(v,sizeof v,"%d",s.desktop_h);set(&s.candidate,"Display","Height",v);gp_config_resolve(&s.candidate);}
 fprintf(stderr,"[graphics-menu] opened preset=%s\n",gp_config_string(&s.candidate,"Graphics","Preset"));
}
static void close_page(void){
 if(s.pointer_inside){int x=(int)s.pointer_x-16,y=(int)s.pointer_y-16;if(x<0)x=0;if(x>607)x=607;if(y<0)y=0;if(y>447)y=447;MEM32(0x5052ec)=x;MEM32(0x5052f0)=y;}
 gp_native_engine_menu_cursor(0);s.closing=0;s.active=0;gp_render_menu_controls(0);gp_input_menu_pointer(0);consume();MEM8(0x50697e)|=6;MEM8(0x506983)=0x80;}
int gp_graphics_menu_tick(void){
 if(!s.ready)return 0;
 if(s.closing){close_page();return 2;}
 if(!s.active)begin();
 uint8_t held[256],p[256]={0};unsigned buttons=0,generation;int focus;gp_input_snapshot(held,&buttons,&focus,&generation);
 int boundary=!s.seen||!focus||!s.focus||generation!=s.generation;
 if(!boundary)for(int i=0;i<256;i++)p[i]=(held[i]&0x80)&&!(s.previous[i]&0x80);
 memcpy(s.previous,held,256);s.seen=1;s.focus=focus;s.generation=generation;
 if(boundary){s.release=1;s.drag=s.slider=0;}
 int wheel;SDL_AtomicLock(&s.input_lock);wheel=s.wheel;s.wheel=0;SDL_AtomicUnlock(&s.input_lock);
 if(s.confirmation&&(!focus||(int32_t)(SDL_GetTicks()-s.deadline)>=0))s.request=3;
 if(s.release){int any=buttons!=0;for(int i=0;i<256;i++)any|=held[i]&0x80;if(focus&&!any)s.release=0;consume();return 1;}
 float x=0,y=0;unsigned mouse=0;int inside=gp_settings_pointer(&x,&y,&mouse),click=inside&&(mouse&SDL_BUTTON_LMASK)&&!(s.previous_buttons&SDL_BUTTON_LMASK);s.previous_buttons=mouse;
 if(inside&&(!s.pointer_inside||x!=s.pointer_x||y!=s.pointer_y||click))s.pointer_mode=1;
 s.pointer_inside=inside;s.pointer_x=x;s.pointer_y=y;s.hover=inside?hit_row(x,y):-1;
 if(s.request){consume();return 1;}
 if(s.confirmation){
  if(p[1]||p[0xcb]||(click&&s.hover==CANCEL_ROW))s.request=3;
  else if(p[0x1c]||p[0x9c]||(click&&s.hover==OK_ROW))s.request=2;
  consume();return 1;
 }
 if(*s.message){if(p[1]||p[0x1c]||p[0x9c]||click)s.message[0]=0;consume();return 1;}
 if(p[1]){close_page();return 2;}
 int navigation=p[0xc8]||p[0xd0]||p[0x0f]||p[0xc9]||p[0xd1]||p[0xc7]||p[0xcf];
 if(navigation||p[0xcb]||p[0xcd]||p[0x1c]||p[0x9c])s.pointer_mode=0;
 if(p[0xc8])s.row=(s.row+OK_ROW)%(OK_ROW+1);if(p[0xd0]||p[0x0f])s.row=(s.row+1)%(OK_ROW+1);
 if(p[0xc9])s.row=s.row>VISIBLE_ROWS?s.row-VISIBLE_ROWS:0;if(p[0xd1])s.row=s.row+VISIBLE_ROWS<OK_ROW?s.row+VISIBLE_ROWS:OK_ROW;
 if(p[0xc7])s.row=0;if(p[0xcf])s.row=OK_ROW;
 if(navigation)follow_row();
 if(wheel&&!s.slider){s.first-=wheel*2;if(s.first<1)s.first=1;if(s.first>LAST_FIRST)s.first=LAST_FIRST;}
 if(p[0xcb])change(-1);if(p[0xcd])change(1);
 if(p[0x1c]||p[0x9c]){if(s.row==CANCEL_ROW){close_page();return 2;}if(s.row==OK_ROW)s.request=1;}
 if(click){
  if(x>=527&&x<=545&&y>=TRACK_TOP&&y<TRACK_TOP+TRACK_HEIGHT)s.drag=1;
  else if(s.hover==CANCEL_ROW){close_page();return 2;}
  else if(s.hover==OK_ROW)s.request=1;
  else if(s.hover>=0&&s.hover<GP_GRAPHICS_COUNT){
   s.row=s.hover;
   /* Labels and values only select. Arrows step; enabled tracks drag. */
   if(x>=298&&x<328)change(-1);else if(x>=498&&x<524)change(1);
   else if(gp_graphics_options[s.row].high&&!gp_graphics_disabled(&s.candidate,s.row)&&x>=slider_left-5&&x<=slider_left+SLIDER_WIDTH+5){s.slider=s.row+1;slider_change(s.row,x);}
  }
 }
 if(!(mouse&SDL_BUTTON_LMASK))s.drag=s.slider=0;
 if(s.slider&&inside)slider_change(s.slider-1,x);
 if(s.drag){s.first=1+gp_settings_scroll_to(y,TRACK_TOP,TRACK_HEIGHT,GP_GRAPHICS_COUNT-1,VISIBLE_ROWS);}
 s.hover=inside?hit_row(x,y):-1;
 consume();return 1;
}
static int display_changed(void){return gp_config_int(&s.candidate,"Display","Width")!=gp_config_int(&s.accepted,"Display","Width")||gp_config_int(&s.candidate,"Display","Height")!=gp_config_int(&s.accepted,"Display","Height")||strcmp(gp_config_string(&s.candidate,"Display","ResolutionMode"),gp_config_string(&s.accepted,"Display","ResolutionMode"));}
static void restore_display(void){SDL_Window *w=gp_render_window();if(!w)return;SDL_SetWindowFullscreen(w,0);SDL_SetWindowDisplayMode(w,&s.old_mode);SDL_SetWindowSize(w,s.old_w,s.old_h);SDL_SetWindowFullscreen(w,s.old_flags&(SDL_WINDOW_FULLSCREEN|SDL_WINDOW_FULLSCREEN_DESKTOP));}
static int preview_display(void){
 SDL_Window *w=gp_render_window();if(!w)return 0;SDL_GetWindowSize(w,&s.old_w,&s.old_h);SDL_GetWindowDisplayMode(w,&s.old_mode);s.old_flags=SDL_GetWindowFlags(w);
 int width=gp_config_int(&s.candidate,"Display","Width"),height=gp_config_int(&s.candidate,"Display","Height");
 if(!gp_config_int(&s.candidate,"Display","Fullscreen")){SDL_SetWindowSize(w,width,height);return 1;}
 if(!strcmp(gp_config_string(&s.candidate,"Display","ResolutionMode"),"desktop"))return SDL_SetWindowFullscreen(w,SDL_WINDOW_FULLSCREEN_DESKTOP)==0;
 SDL_DisplayMode want={0},got;want.w=width;want.h=height;int display=SDL_GetWindowDisplayIndex(w);
 if(!SDL_GetClosestDisplayMode(display,&want,&got)||got.w!=width||got.h!=height)return 0;
 return !SDL_SetWindowDisplayMode(w,&got)&&!SDL_SetWindowFullscreen(w,SDL_WINDOW_FULLSCREEN);
}

static void persist(void){
 GPConfigChange changes[32];GPConfig merged;size_t n=gp_graphics_changes(&s.candidate,changes,32);
 if(gp_config_store(s.path,&s.opened,changes,n,&merged,s.message,sizeof s.message)){
  if(s.confirmation)restore_display();s.apply(&s.preview,NULL,0);s.confirmation=0;fprintf(stderr,"[graphics-menu] save rejected: %s\n",s.message);return;
 }
 s.accepted=merged;s.candidate=merged;gp_graphics_menu_project(&merged);s.confirmation=0;
 fprintf(stderr,"[graphics-menu] saved preset=%s restart=0\n",gp_config_string(&merged,"Graphics","Preset"));
 s.closing=1; /* Close on the next OEM input tick, just like Cancel, without a second click. */
}
void gp_graphics_menu_present(void){
 if(!s.active||!s.request)return;int request=s.request;s.request=0;
 if(request==3){restore_display();s.apply(&s.preview,NULL,0);s.confirmation=0;s.candidate=s.preview;snprintf(s.message,sizeof s.message,"Display change reverted. Previous settings restored.");fprintf(stderr,"[graphics-menu] resolution reverted\n");return;}
 if(request==2){persist();return;}
 s.preview=s.accepted;gp_config_resolve(&s.candidate);
 if(!s.apply(&s.candidate,s.message,sizeof s.message)){s.apply(&s.preview,NULL,0);if(!*s.message)snprintf(s.message,sizeof s.message,"Graphics change failed. Previous settings retained.");return;}
 if(display_changed()){
  if(!preview_display()){restore_display();s.apply(&s.preview,NULL,0);snprintf(s.message,sizeof s.message,"Display mode unavailable. Previous settings restored.");return;}
  s.confirmation=1;s.deadline=SDL_GetTicks()+15000;s.release=1;fprintf(stderr,"[graphics-menu] resolution preview, 15 second confirmation\n");
 }else persist();
}
static int atlas(int which){
 font_atlas *a=&fonts[which];if(a->texture)return 1;
 /* Exact accepted v4 glyph pixels; fixed-size alpha format bounds all reads. */
 FILE *file=fopen(s.font,"rb");if(!file)return 0;
 unsigned char header[104];const size_t pixels=4096u*1728u;
 if(fread(header,1,sizeof header,file)!=sizeof header||memcmp(header,"GPUIF001",8)){fclose(file);return 0;}
 for(int i=0;i<96;i++)if(!header[8+i]||header[8+i]>16){fclose(file);return 0;}
 uint8_t *alpha=malloc(pixels),*rgba=malloc(pixels*4);
 if(!alpha||!rgba){free(alpha);free(rgba);fclose(file);return 0;}
 int valid=fread(alpha,1,pixels,file)==pixels&&fgetc(file)==EOF;fclose(file);
 if(!valid){free(alpha);free(rgba);return 0;}
 for(size_t i=0;i<pixels;i++){rgba[i*4]=rgba[i*4+1]=rgba[i*4+2]=255;rgba[i*4+3]=alpha[i];}
 for(int i=0;i<96;i++)a->advance[i]=header[8+i]*16;
 a->cell_w=256;a->cell_h=288;a->texture=gp_render_texture_rgba(4096,1728,rgba,pixels*4,1);
 free(alpha);free(rgba);return a->texture!=0;
}
static float sx,sy,scale;
static int quad(float x,float y,float w,float h,uint32_t texture,float u,float v,float uw,float vh,unsigned colour){
 uint8_t r=colour>>24,g=colour>>16,b=colour>>8,a=colour;
 gp_render_vertex q[]={{sx+x*scale,sy+y*scale,0,1,u,v,{r,g,b,a}},
 {sx+(x+w)*scale,sy+y*scale,0,1,u+uw,v,{r,g,b,a}},
 {sx+(x+w)*scale,sy+(y+h)*scale,0,1,u+uw,v+vh,{r,g,b,a}},
 {sx+x*scale,sy+(y+h)*scale,0,1,u,v+vh,{r,g,b,a}}};const uint32_t ix[]={0,1,2,0,2,3};
 return gp_render_draw(GP_RENDER_UI,texture,q,4,ix,6);
}
static int box(float x,float y,float w,float h,unsigned c){return quad(x,y,w,h,0,0,0,0,0,c);}
static int text(const char *str,float x,float y,float size,unsigned colour,int heading){
 if(!atlas(heading))return 0;font_atlas *a=&fonts[heading];float f=size/256;
 for(;*str;str++){unsigned ch=(unsigned char)*str;if(ch<32||ch>=128)ch='?';unsigned n=ch-32;
  if(!quad(x,y,a->cell_w*f,a->cell_h*f,a->texture,(n%16)/16.f,(n/16)/6.f,1/16.f,1/6.f,colour))return 0;x+=a->advance[n]*f;
 }return 1;
}
void gp_settings_arrow(float x,float y,int right,unsigned colour){
 uint8_t r=colour>>24,g=colour>>16,b=colour>>8,a=colour;float tip=right?x+5:x,base=right?x:x+5;
 gp_render_vertex v[]={{sx+tip*scale,sy+(y+5)*scale,0,1,0,0,{r,g,b,a}},{sx+base*scale,sy+y*scale,0,1,0,0,{r,g,b,a}},{sx+base*scale,sy+(y+10)*scale,0,1,0,0,{r,g,b,a}}};const uint32_t ix[]={0,1,2};gp_render_draw(GP_RENDER_UI,0,v,3,ix,3);
}
static float text_width(const char *str,float size){
 if(!atlas(0))return 0;float width=0;for(const char *p=str;*p;p++){unsigned ch=(unsigned char)*p;if(ch<32||ch>=128)ch='?';width+=fonts[0].advance[ch-32]*size/256;}
 return width;
}
static void text_center(const char *str,float centre,float y,float size,unsigned colour){text(str,centre-text_width(str,size)/2,y,size,colour,0);}
static void centered(const char *str,float y,float size,unsigned colour){text_center(str,320,y,size,colour);}
static void row_draw(int row,float y){
 const GPGraphicsOption *o=&gp_graphics_options[row];int disabled=gp_graphics_disabled(&s.candidate,row),hot=highlighted(row);
 unsigned c=disabled?0x7f878cff:hot?0xffd99cff:0xd1dddfff;
 if(hot)box(96,y,428,ROW_HEIGHT,0x254c6890);text(o->label,100,y+2,16,c,0);
 char label[96];gp_graphics_label(&s.candidate,row,label,sizeof label);
 if(o->high){int value=gp_config_int(&s.candidate,o->section,o->key);
  snprintf(label,sizeof label,row==GP_GRAPHICS_FOV?"%d":"%d%%",value);
  float start=slider_left;
  box(start,y+15,100,2,0x526773ff);box(start,y+15,100.f*(value-o->low)/(o->high-o->low),2,disabled?0x66717cff:0xb5d4b2ff);
  box(start-2+100.f*(value-o->low)/(o->high-o->low),y+11,4,10,c);
  text_center(label,slider_value_centre,y+3,14,c);
 }else text_center(label,412.5f,y+2,row==1?14:16,c);
 gp_settings_arrow(310,y+7,0,can_change(row,-1)?c:0x646b71ff);
 gp_settings_arrow(510,y+7,1,can_change(row,1)?c:0x646b71ff);
}
static void buttons(const char *left,const char *right){
 if(highlighted(CANCEL_ROW))box(96,432,124,27,0x254c68b0);
 if(right&&highlighted(OK_ROW))box(440,432,84,27,0x254c68b0);
 text(left,100,435,18,highlighted(CANCEL_ROW)?0xffd99cff:0xb5d4b2ff,0);
 if(right)text(right,520-text_width(right,18),435,18,highlighted(OK_ROW)?0xffd99cff:0xb5d4b2ff,0);
}
int gp_settings_cursor(float x,float y){
 /* Same original 32x32 target resource and centre hotspot used at 42CFB8. */
 uint32_t handle=MEM32(0x506404);if(!handle)return 1;
 gp_engine_sprite cursor={0,0,32,32,(int)(sx+(x-16)*scale),(int)(sy+(y-16)*scale),
  (int)(32*scale),(int)(32*scale),{255,255,255,255}};
 return gp_native_engine_sprite_draw(handle,&cursor);
}
static int target_cursor(void){return !s.pointer_inside || !s.focus || gp_settings_cursor(s.pointer_x,s.pointer_y);}
void gp_settings_box(float x,float y,float w,float h,unsigned colour){box(x,y,w,h,colour);}
void gp_settings_text(const char *str,float x,float y,float size,unsigned colour){text(str,x,y,size,colour,0);}
void gp_settings_center(const char *str,float x,float y,float size,unsigned colour){text_center(str,x,y,size,colour);}
void gp_settings_scrollbar(float top,float height,int total,int visible,int first) {
 float thumb=height*visible/total;
 box(532,top,7,height,0x25394a90);
 box(530,top+(total>visible?first*(height-thumb)/(total-visible):0),11,thumb,0x86a3b5d0);
}
int gp_settings_scroll_to(float y,float top,float height,int total,int visible) {
 if(total<=visible)return 0;
 float thumb=height*visible/total;
 int first=(int)lroundf((y-top-thumb/2)*(total-visible)/(height-thumb));
 return first<0?0:first>total-visible?total-visible:first;
}
static void message_draw(void){
 char line[100];const char *p=s.message;float y=230;
 while(*p&&y<380){size_t n=strlen(p);if(n>90){n=90;while(n&&p[n]!=' ')n--;if(!n)n=90;}
  snprintf(line,sizeof line,"%.*s",(int)n,p);centered(line,y,14,0xd1dddfff);p+=n;if(*p==' ')p++;y+=22;
 }
}
int gp_settings_panel(int width,int height){
 scale=fminf(width/640.f,height/480.f);sx=(width-640*scale)/2;sy=(height-480*scale)/2;
 /* Leave the original background's Graphics Setup heading unobstructed. */
 return box(88,100,464,364,0x00000080);
}
int gp_graphics_menu_draw(int width,int height){
 if(!s.active)return 1;
 if(!gp_settings_panel(width,height))return 0;
 if(s.confirmation||*s.message){
  centered(s.confirmation?"KEEP THESE DISPLAY SETTINGS?":"SETTINGS NOTICE",185,19,0xffd99cff);
  if(s.confirmation){char message[100];int remaining=(int32_t)(s.deadline-SDL_GetTicks());if(remaining<0)remaining=0;
   snprintf(message,sizeof message,"Reverting in %d seconds",(remaining+999)/1000);centered(message,230,17,0xd1dddfff);buttons("REVERT","KEEP");
  }else{message_draw();buttons("BACK",NULL);}
  return target_cursor();
 }
 row_draw(0,108);
 const char *section=s.first<GP_GRAPHICS_VIEW?"Display":s.first<GP_GRAPHICS_HUD?"Advanced":"More";
 centered(section,140,19,0xa3c8dcff);
 for(int i=0;i<VISIBLE_ROWS;i++){
  int row=s.first+i;float y=row_y(row);
  if(i&&(row==GP_GRAPHICS_VIEW||row==GP_GRAPHICS_HUD))centered(row==GP_GRAPHICS_VIEW?"Advanced":"More",y-29,19,0xa3c8dcff);
  row_draw(row,y);
 }
 gp_settings_scrollbar(TRACK_TOP,TRACK_HEIGHT,GP_GRAPHICS_COUNT-1,VISIBLE_ROWS,s.first-1);
 buttons("CANCEL","OK");return target_cursor();
}
void gp_graphics_menu_close(void){
 if(s.ready)SDL_DelEventWatch(events,NULL);gp_native_engine_menu_cursor(0);gp_input_menu_pointer(0);for(int i=0;i<2;i++)if(fonts[i].texture)gp_render_texture_release(fonts[i].texture);memset(fonts,0,sizeof fonts);s.ready=s.active=0;gp_render_menu_controls(0);
}
