#include "native_render.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
 assert(!SDL_Init(SDL_INIT_VIDEO));gp_render_options o={.filter=GP_RENDER_NEAREST,.anisotropy=1};
 assert(gp_render_configure(&o)&&gp_render_prepare_window());
 SDL_Window*w=SDL_CreateWindow("Private graphics transition fixture",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(w&&gp_render_open(w));
 void (APIENTRY *param)(GLenum,GLenum,GLint*)=SDL_GL_GetProcAddress("glGetTexParameteriv");
 void (APIENTRY *paramf)(GLenum,GLenum,GLfloat*)=SDL_GL_GetProcAddress("glGetTexParameterfv");assert(param&&paramf);
 unsigned char pixels[8*8*4];memset(pixels,255,sizeof pixels);uint32_t texture=gp_render_texture_rgba(8,8,pixels,sizeof pixels,0);assert(texture);
 unsigned passed=0,unsupported=0;
 for(int round=0;round<2;round++)for(int aa=0;aa<4;aa++)for(int filter=0;filter<6;filter++){
  gp_render_options next={.msaa=aa>=2?(aa==2?2:4):0,.smaa=aa==1,.filter=filter==0?GP_RENDER_NEAREST:filter==1?GP_RENDER_BILINEAR:filter==2?GP_RENDER_SHARP_BILINEAR:GP_RENDER_CRISP,.anisotropy=filter==5?4:filter==4?2:1,.mipmaps=filter>=3,.bloom_strength=70};
  if(!gp_render_update(&next)){if(aa==2&&strstr(gp_render_error(),"sample")){unsupported++;continue;}fprintf(stderr,"update failed: %s\n",gp_render_error());assert(0);}
  GLint min,mag;GLfloat af;param(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,&min);param(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,&mag);paramf(GL_TEXTURE_2D,0x84fe,&af);
  assert(min==(filter==0?GL_NEAREST:filter<3?GL_LINEAR:GL_LINEAR_MIPMAP_LINEAR));assert(mag==(filter==1?GL_LINEAR:GL_NEAREST));assert(af==next.anisotropy);
  const float clear[3]={0};const uint32_t ix[]={0,1,2};gp_render_vertex v[]={{10,10,.2f,1,0,0,{255,255,255,255}},{630,20,.2f,1,1,0,{255,255,255,255}},{300,460,.2f,1,0,1,{255,255,255,255}}};
  for(int phase=0;phase<2;phase++){assert(gp_render_begin(phase,640,480,clear));assert(gp_render_draw(GP_RENDER_OPAQUE,texture,v,3,ix,3));assert(gp_render_end());gp_render_present();}
  passed++;
 }
 /* Invalid capabilities leave the previous renderer usable. */
 o.msaa=3;assert(!gp_render_update(&o));assert(gp_render_texture_release(texture));
 printf("graphics renderer: %u AA/filter transitions passed, %u exact MSAA2 cases unsupported by driver\n",passed,unsupported);gp_render_close();SDL_DestroyWindow(w);SDL_Quit();return 0;
}
