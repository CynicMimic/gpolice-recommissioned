/* Frozen immediate-mode oracle comparison: triangle/line chunk edges and state. */
#include "native_render.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned snap;
static void capture(const char *dir){unsigned char p[128*96*3];assert(gp_render_end()&&gp_render_read_rgb(p,sizeof p));char name[1024];snprintf(name,sizeof name,"%s/frame%02u.ppm",dir,snap++);FILE*f=fopen(name,"wb");assert(f);fprintf(f,"P6\n128 96\n255\n");assert(fwrite(p,1,sizeof p,f)==sizeof p);fclose(f);}
int main(int argc,char**argv){
 assert(argc==2);gp_render_legacy_configure(1);gp_render_version_configure(14);assert(SDL_Init(SDL_INIT_VIDEO)==0);gp_render_options o={.filter=GP_RENDER_NEAREST,.anisotropy=1,.msaa=getenv("GP_TEST_SAMPLES")?(unsigned)atoi(getenv("GP_TEST_SAMPLES")):0};assert(gp_render_configure(&o)&&gp_render_prepare_window());SDL_Window*w=SDL_CreateWindow("private boundaries",0,0,128,96,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(w&&gp_render_open(w));
 const float clear[]={0,0,0};uint8_t fog[]={20,60,100};
 /* Shared vertices deliberately have different first-vertex colours. Each chunk
  * must retain original primitive grouping; final primitives straddle capacity. */
 gp_render_vertex v[]={{0,0,.4f,1,0,0,{255,0,0,255}},{128,0,.4f,.25f,1,0,{0,255,0,128}},{128,96,.4f,.5f,1,1,{0,0,255,255}},{0,96,.4f,1,0,1,{255,255,0,255}}};
 uint32_t *ix=malloc(65538*sizeof *ix);assert(ix);
 const unsigned counts[]={4092,4095,24576,65538};
 for(unsigned pass=0;pass<4;pass++)for(unsigned flat=0;flat<2;flat++){
  unsigned n=counts[pass];for(unsigned i=0;i<n;i+=3){ix[i]=(i/3)%2?3:0;ix[i+1]=1;ix[i+2]=2;}
  gp_render_material m={.depth_test=1,.depth_write=1,.flat_shading=flat,.affine_texture=flat};
  assert(gp_render_begin(GP_RENDER_GAME,128,96,clear));assert(gp_render_draw_material(&m,0,v,4,ix,n,.7f,fog));capture(argv[1]);
 }
 for(unsigned pass=0;pass<2;pass++){
  unsigned n=pass?4094:4092;for(unsigned i=0;i<n;i++)ix[i]=i%4;
  gp_render_material m={.flat_shading=pass};assert(gp_render_begin(GP_RENDER_GAME,128,96,clear));
  gp_render_vertex *lines=malloc(n*sizeof *lines);assert(lines);for(unsigned i=0;i<n;i++)lines[i]=v[ix[i]];
  assert(gp_render_lines_material(&m,lines,n));capture(argv[1]);free(lines);
 }
 /* Preserve the legacy material contract across every blend/flat/affine/keyed
  * combination, including the existing post-modulation alpha-test behavior. */
 uint8_t texels[3*5*4];for(int i=0;i<15;i++){texels[i*4]=(i%3)*127;texels[i*4+1]=(i/3)*60;texels[i*4+2]=180;texels[i*4+3]=i%3?255:0;}
 uint32_t texture=gp_render_texture_rgba(3,5,texels,sizeof texels,1);assert(texture);
 const uint32_t quad[]={0,1,2,0,2,3};
 for(unsigned style=0;style<32;style++){
  gp_render_material m={.blend=style&3,.cutout=!!(style&4),.flat_shading=!!(style&8),.affine_texture=!!(style&16),.depth_test=1,.depth_write=1};
  assert(gp_render_begin(GP_RENDER_GAME,128,96,clear));
  assert(gp_render_draw_material(&m,texture,v,4,quad,6,.7f,fog));capture(argv[1]);
 }
 assert(gp_render_texture_release(texture));
 free(ix);gp_render_close();SDL_DestroyWindow(w);SDL_Quit();puts("chunk boundaries and shared-vertex flat/smooth triangles and lines completed");
}
