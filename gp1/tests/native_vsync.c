/* A change of V-Sync that the driver refuses is reported, and nothing else is.
 * (docs/GRAPHICS-MENU.md#vsync-refused) The driver's answer is replaced here. */
#include "../src/render/native_render.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int refuse,asked=-9;
int SDL_GL_SetSwapInterval(int interval){asked=interval;return refuse?SDL_SetError("refused by the test"):0;}
int main(void){
 if(SDL_Init(SDL_INIT_VIDEO)){printf("SKIP no display: %s\n",SDL_GetError());return 77;}
 gp_render_options o={.filter=GP_RENDER_NEAREST,.anisotropy=1},next;
 assert(gp_render_configure(&o)&&gp_render_prepare_window());
 SDL_Window *w=SDL_CreateWindow("Private V-Sync fixture",0,0,320,240,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
 if(!w||!gp_render_open(w)){printf("SKIP no renderer: %s %s\n",SDL_GetError(),gp_render_error());return 77;}
 /* A driver without V-Sync control refuses "off" as well. Other changes must still work. */
 refuse=1;next=o;next.filter=GP_RENDER_BILINEAR;assert(gp_render_update(&next));
 next.vsync=1;assert(!gp_render_update(&next));assert(strstr(gp_render_error(),"V-Sync is unavailable"));
 refuse=0;assert(gp_render_update(&next)&&asked==1);
 /* On, and the driver will not turn it off. */
 refuse=1;next.vsync=0;assert(!gp_render_update(&next)&&"V-Sync stayed on, and that was reported as a success");
 assert(strstr(gp_render_error(),"could not be turned off"));
 refuse=0;assert(gp_render_update(&next)&&asked==0);
 refuse=1;assert(gp_render_update(&next));
 puts("V-Sync: refused changes reported in both directions, other changes unaffected");
 gp_render_close();SDL_DestroyWindow(w);SDL_Quit();return 0;
}
