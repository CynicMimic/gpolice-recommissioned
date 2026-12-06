/* Complete, deterministic shadow-work benchmark. Readback brackets GPU work;
 * submission timing is CPU wall time and may include driver backpressure. */
#include "native_render.h"
#include "shadows/vehicle_shadows.h"
#include "shadows/models.h"
#include "shadows/vehicle_sources.c"
#include <SDL2/SDL.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum {W=1280,H=960,NX=100,NZ=50,CASTERS=36,FRAMES=90,OPACITY=179};
static gp_native_shadow_camera camera={.position={0,100000,0},
 .matrix={16384,0,0,0,0,-16384,0,16384,0},.focal_x=1600,.focal_y=1200,
 .view={.width=W,.height=H,.origin_x=W/2,.origin_y=H/2,.near_depth=1,.far_depth=32767}};
static const int16_t identity[9]={16384,0,0,0,16384,0,0,0,16384};
static int slopes;
static gp_render_vertex project(float x,float z){
 float y=slopes?x*.025f+z*.0125f:0;float depth=100000-y;
 return (gp_render_vertex){W/2+x*800/depth,H/2-z*600/depth,
 (float)(32767./32766.*(1.-16./depth)),16.f/depth,0,0,{120,120,120,255}};
}
static gp_render_vertex ground[NX*NZ*4];
static uint32_t indices[NX*NZ*6];
int main(int argc,char **argv){
 int gpu=argc<2||strcmp(argv[1],"cpu");unsigned samples=argc>2?(unsigned)atoi(argv[2]):2;
 int large_floor=argc>3&&!strcmp(argv[3],"large-floor");
 int moving=argc>3&&!large_floor;slopes=moving;
 unsigned nx=large_floor?1:NX,nz=large_floor?1:NZ;
 float tile_width=160000.f/nx,tile_depth=160000.f/nz;
 const gp_vehicle_source *selected[CASTERS];unsigned used=0;
 for(size_t i=0;i<sizeof sources/sizeof *sources&&used<CASTERS;i++){
  int duplicate=0;for(unsigned j=0;j<used;j++)if(selected[j]->vertices==sources[i].vertices)duplicate=1;
  if(!duplicate)selected[used++]=&sources[i];
 }
 assert(used==CASTERS);
 for(unsigned z=0;z<nz;z++)for(unsigned x=0;x<nx;x++){
  unsigned i=z*nx+x;float x0=-80000+x*tile_width,z0=-80000+z*tile_depth;
  ground[i*4]=project(x0,z0);ground[i*4+1]=project(x0+tile_width,z0);
  ground[i*4+2]=project(x0+tile_width,z0+tile_depth);ground[i*4+3]=project(x0,z0+tile_depth);
  const uint32_t q[6]={0,1,2,0,2,3};for(unsigned j=0;j<6;j++)indices[i*6+j]=i*4+q[j];
 }
 assert(SDL_Init(SDL_INIT_VIDEO)==0);gp_render_options options={.msaa=samples,.filter=GP_RENDER_NEAREST,.anisotropy=1,.shadow_softness=6};
 assert(gp_render_configure(&options)&&gp_render_prepare_window());
 SDL_Window *window=SDL_CreateWindow("Shadow benchmark",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
 assert(window&&gp_render_open(window));gp_vehicle_shadows *s=gp_vehicle_shadows_create();assert(s);
 if(gpu)assert(gp_vehicle_shadows_stencil(s,gp_render_shadow_stencil));
 gp_vehicle_source src={.name="Havoc",.vertices=havoc_source.v,.triangles=havoc_source.t,.nv=havoc_source.nv,.nt=havoc_source.nt};
 uint64_t cpu=0,complete=0;uint8_t pixel[4];const float black[3]={0};const uint8_t fog[3]={0};
 const gp_render_material opaque={.blend=GP_BLEND_OFF,.depth_test=1,.depth_write=1};
 for(unsigned f=0;f<FRAMES+10;f++){
  assert(gp_render_begin(GP_RENDER_GAME,W,H,black));gp_vehicle_shadows_begin(s);gp_vehicle_shadows_camera(s,&camera);
  assert(gp_render_draw_material(&opaque,0,ground,nx*nz*4,indices,nx*nz*6,1,fog));
  assert(gp_render_debug_color_at(0,0,pixel));uint64_t start=SDL_GetPerformanceCounter();
  for(unsigned i=0;i<nx*nz;i++){uint32_t q[6]={0,1,2,0,2,3};gp_vehicle_shadows_surface(s,ground+i*4,4,q,6);}
  for(unsigned i=0;i<CASTERS;i++){
   int32_t origin[3]={((int)(i%6)-3)*16000+8000,12000,((int)(i/6)-3)*16000+8000};
   /* Exact changing pose every frame: do not benchmark a motionless cache. */
   int16_t basis[9];memcpy(basis,identity,sizeof basis);basis[1]=(int16_t)((f%10)*160);
   if(moving){
    double angle=(f*0.011+i*0.17);basis[0]=basis[8]=(int16_t)lround(cos(angle)*16384);
    basis[2]=-(int16_t)lround(sin(angle)*16384);basis[6]=-basis[2];basis[1]=0;
   }
   assert(gp_vehicle_shadows_add(s,i+1,moving?selected[i]:&src,origin,basis,256));
  }
  assert(gp_vehicle_shadows_submit(s,OPACITY,1));uint64_t submitted=SDL_GetPerformanceCounter();
  assert(gp_render_debug_color_at(W/2,H/2,pixel));uint64_t finished=SDL_GetPerformanceCounter();
  if(f>=10){cpu+=submitted-start;complete+=finished-start;}
  assert(gp_render_end());
 }
 unsigned char *pixels=malloc(W*H*3);assert(pixels&&gp_render_read_rgb(pixels,W*H*3));
 unsigned dark=0;for(int y=100;y<H-100;y++)for(int x=100;x<W-100;x++)if(pixels[(y*W+x)*3]<50)dark++;
 assert(dark>100);
 const char *output=getenv("GP_SHADOW_BENCH_IMAGE");if(output){FILE *file=fopen(output,"wb");assert(file);
  fprintf(file,"P6\n%d %d\n255\n",W,H);for(int y=H-1;y>=0;y--)assert(fwrite(pixels+y*W*3,1,W*3,file)==W*3);fclose(file);}
 free(pixels);
 printf("{\"dark_pixels\":%u,\"dark_threshold\":50,\"opacity\":%u,\"scenario\":\"%s\",\"backend\":\"%s\",\"frames\":%u,\"casters\":%u,\"receiver_triangles\":%u,\"samples\":%u,\"cpu_submit_ms\":%.6f,\"complete_ms\":%.6f}\n",
  dark,OPACITY,large_floor?"large-floor":moving?"sloped-changing":"flat-cached",gpu?"stencil":"cpu",FRAMES,CASTERS,nx*nz*2,samples,1000.*cpu/SDL_GetPerformanceFrequency()/FRAMES,1000.*complete/SDL_GetPerformanceFrequency()/FRAMES);
 gp_vehicle_shadows_destroy(s);gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 0;
}
