#define _POSIX_C_SOURCE 200809L
#include "native_render.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static double clock_seconds(clockid_t c){struct timespec t;clock_gettime(c,&t);return t.tv_sec+t.tv_nsec*1e-9;}
int main(int argc,char**argv){
 assert(argc==2);assert(SDL_Init(SDL_INIT_VIDEO)==0);gp_render_legacy_configure(1);gp_render_version_configure(14);
 gp_render_options o={.filter=GP_RENDER_NEAREST,.anisotropy=1};assert(gp_render_configure(&o)&&gp_render_prepare_window());
 SDL_Window *window=SDL_CreateWindow("private legacy comparison",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(window&&gp_render_open(window));
 void (*finish)(void)=SDL_GL_GetProcAddress("glFinish");assert(finish);
 uint8_t tex[3*5*4];for(int i=0;i<15;i++){tex[i*4]=(i%3)*127;tex[i*4+1]=(i/3)*60;tex[i*4+2]=200;tex[i*4+3]=i%4?255:0;}
 uint32_t texture=gp_render_texture_rgba(3,5,tex,sizeof tex,1);assert(texture);float black[3]={0};uint32_t ix[]={0,1,2,0,2,3};uint8_t fog[]={9,14,26};double wall=0,cpu=0;
 for(int frame=0;frame<230;frame++){
  double w0=clock_seconds(CLOCK_MONOTONIC),c0=clock_seconds(CLOCK_THREAD_CPUTIME_ID);
  assert(gp_render_begin(GP_RENDER_GAME,640,480,black));
  for(int i=0;i<3072;i++){
   float x=(i%64)*10,y=(i/64)*10;int style=(i/8)%4;
   gp_render_vertex v[]={{x,y,.5f,1,0,0,{240,80,30,255}},{x+10,y,.5f,.25f,1,0,{80,240,30,255}},{x+10,y+10,.5f,.5f,1,1,{30,80,240,160}},{x,y+10,.5f,1,0,1,{240,240,90,255}}};
   gp_render_material m={.blend=style==3?GP_BLEND_ALPHA:GP_BLEND_OFF,.depth_test=1,.depth_write=1,.flat_shading=style==1,.affine_texture=style==2,.cutout=style==0};
   assert(gp_render_draw_material(&m,texture,v,4,ix,6,style==0?.6f:1,fog));
  }
  assert(gp_render_end());finish();
  if(frame>=30){cpu+=clock_seconds(CLOCK_THREAD_CPUTIME_ID)-c0;wall+=clock_seconds(CLOCK_MONOTONIC)-w0;}
 }
 uint8_t pixels[640*480*3];assert(gp_render_read_rgb(pixels,sizeof pixels));FILE *f=fopen(argv[1],"wb");assert(f);fprintf(f,"P6\n640 480\n255\n");assert(fwrite(pixels,1,sizeof pixels,f)==sizeof pixels);fclose(f);
 gp_render_info info;assert(gp_render_get_info(&info));printf("BENCH frames=200 wall_ms=%.9f thread_cpu_ms=%.9f draws_per_frame=%.2f triangles_per_frame=%.2f driver=%s\n",wall*5,cpu*5,info.draw_calls/230.,info.triangles/230.,info.renderer);
 gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 0;
}
