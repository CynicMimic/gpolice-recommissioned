/* Deterministic synthetic GPU comparison, not whole-game FPS. */
#include "native_render.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static const int W=3200,H=2000;
static void quad(float x,float y,float w,float h,float raw){
 float z=32768.f/32767*(1-16/raw);
 gp_render_vertex v[4]={{x,y,z,16/raw,0,0,{100,120,140,255}},{x+w,y,z,16/raw,1,0,{100,120,140,255}},{x+w,y+h,z,16/raw,1,1,{100,120,140,255}},{x,y+h,z,16/raw,0,1,{100,120,140,255}}};
 gp_render_material m={.depth_test=1,.depth_write=1};uint32_t ix[]={0,1,2,0,2,3};uint8_t fog[3]={0};
 assert(gp_render_draw_material(&m,0,v,4,ix,6,1,fog));
}
int main(int argc,char **argv){
 unsigned samples=argc>1?atoi(argv[1]):2;
 assert(SDL_Init(SDL_INIT_VIDEO)==0);gp_render_options opt={.msaa=samples,.filter=GP_RENDER_NEAREST,.anisotropy=1};
 assert(gp_render_configure(&opt)&&gp_render_prepare_window());SDL_Window *w=SDL_CreateWindow("Private haze benchmark",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(w&&gp_render_open(w));
 void (APIENTRY *gen)(GLsizei,GLuint*)=SDL_GL_GetProcAddress("glGenQueries");
 void (APIENTRY *stamp)(GLuint,GLenum)=SDL_GL_GetProcAddress("glQueryCounter");
 void (APIENTRY *get)(GLuint,GLenum,GLuint64*)=SDL_GL_GetProcAddress("glGetQueryObjectui64v");
 void (APIENTRY *del)(GLsizei,const GLuint*)=SDL_GL_GetProcAddress("glDeleteQueries");assert(gen&&stamp&&get&&del);
 GLuint q[3];gen(3,q);float black[3]={0};
 gp_haze_frame f={.colour={.2,.2,0},.camera_y=12000,.origin_x=W/2,.origin_y=H/2,.focal_x=W,.focal_y=W,.near_depth=1,.far_depth=32768,.ceiling=65536,.density=1.f/262144};f.inverse[0]=f.inverse[4]=f.inverse[8]=1;
 if(getenv("GP_HAZE_BENCH_ELEVATED")){f.base_height=157286;f.ceiling=78643;f.fade_start=248352;f.fade_end=276736;f.camera_y=70000;}
 if(getenv("GP_HAZE_BENCH_CURRENT")){f.base_height=262144*.4f;f.ceiling=262144*.4f;f.fade_start=248352;f.fade_end=276736;f.camera_y=70000;}
 int grid=getenv("GP_HAZE_BENCH_DENSE")?80:4;
 for(int pass=0;pass<4;pass++){
  int on=pass==1||pass==2;double total=0,haze=0;
  for(int i=0;i<40;i++){
   assert(gp_render_begin(GP_RENDER_GAME,W,H,black));if(on)assert(gp_render_haze_set(&f));
   for(int j=0;j<grid*grid;j++)quad((j%grid)*W/(float)grid,(j/grid)*H/(float)grid,W/(float)grid,H/(float)grid,20000+(j%16)*26000);
   /* Flush opaque work before measuring atmosphere separately. */
   uint8_t px[4];assert(gp_render_debug_color_at(0,0,px));stamp(q[0],GL_TIMESTAMP);
   assert(gp_render_haze_opaque_end());stamp(q[1],GL_TIMESTAMP);
   assert(gp_render_world_effects_end()&&gp_render_end());stamp(q[2],GL_TIMESTAMP);
   GLuint64 t[3];for(int k=0;k<3;k++)get(q[k],GL_QUERY_RESULT,&t[k]);
   if(i>=8){haze+=(t[1]-t[0])*1e-6;total+=(t[2]-t[0])*1e-6;}
  }
  printf("BENCH pass=%d haze=%d samples=%u composite_ms=%.6f composite_resolve_present_ms=%.6f frames=32 dimensions=%dx%d\n",pass,on,samples,haze/32,total/32,W,H);fflush(stdout);
 }
 del(3,q);gp_render_close();SDL_DestroyWindow(w);SDL_Quit();
}
