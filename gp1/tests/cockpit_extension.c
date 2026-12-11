#include "cockpit_extension.h"
#include "render/engine_geometry.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned char memory[0x600000],before[0x600000];
static unsigned packets;static int sweep;static int active=1;static gp_render_phase phase=GP_RENDER_GAME;
static gp_render_vertex first[4];
int hle_vm_read(uint32_t a,void *out,size_t n){if(a>sizeof memory||n>sizeof memory-a)return 0;memcpy(out,memory+a,n);return 1;}
static void put(uint32_t a,uint32_t v){memcpy(memory+a,&v,4);}
int gp_native_engine_active(void){return active;}
int gp_native_engine_phase(gp_render_phase *p){*p=phase;return 1;}
int gp_native_engine_view(gp_engine_view *p){*p=(gp_engine_view){.width=3200,.height=2000,.near_depth=1,.far_depth=32767,.palette=0x20000};return 1;}
const char *gp_render_error(void){return "fixture draw failed";}
/* Viewport-space acceptance areas from the user's six marked regions.
 * Sample triangle coverage, so an accidental broad shoulder fails even if
 * the polygon's starting edge still joins the correct OEM vertices. */
static int marked(float x,float y){
 x/=2; y/=2;
 return ((x<=332||x>=1268)&&y>=650&&y<=730)||
        (((x>=260&&x<=470)||(x>=1130&&x<=1340))&&y>=920)||
        (((x>=565&&x<=710)||(x>=890&&x<=1035))&&y>=965);
}
static float side(const gp_render_vertex *a,const gp_render_vertex *b,float x,float y){return (b->x-a->x)*(y-a->y)-(b->y-a->y)*(x-a->x);}
static void check_marked(const gp_render_vertex *v,const uint32_t *ix,size_t count){
 for(size_t t=0;t<count;t+=3){
  const gp_render_vertex *a=&v[ix[t]],*b=&v[ix[t+1]],*c=&v[ix[t+2]];
  float xmin=fmaxf(0,fminf(a->x,fminf(b->x,c->x))),xmax=fminf(3200,fmaxf(a->x,fmaxf(b->x,c->x)));
  float ymin=fmaxf(0,fminf(a->y,fminf(b->y,c->y))),ymax=fminf(2000,fmaxf(a->y,fmaxf(b->y,c->y)));
  for(float y=ymin+.5f;y<ymax;y+=4)for(float x=xmin+.5f;x<xmax;x+=4){
   float ab=side(a,b,x,y),bc=side(b,c,x,y),ca=side(c,a,x,y);
   if((ab>=0&&bc>=0&&ca>=0)||(ab<=0&&bc<=0&&ca<=0))assert(marked(x,y));
  }
 }
}
/* Cockpit shadows capture the extension's fills; nothing is captured here. */
void gp_native_material_cockpit_draw(uint32_t t,int c,const gp_render_vertex *v,size_t n,const uint32_t *i,size_t ni){(void)t;(void)c;(void)v;(void)n;(void)i;(void)ni;}
int gp_render_draw_material(const gp_render_material *m,uint32_t tex,const gp_render_vertex *v,size_t n,const uint32_t *idx,size_t ni,float vis,const uint8_t fog[3]){
 assert(m&&m->blend==GP_BLEND_OFF&&!m->depth_test&&!m->depth_write&&!tex&&vis==1&&fog);
 assert(n>=3&&n<=6&&ni==3*(n-2));
 for(size_t i=0;i<n;i++){assert(isfinite(v[i].x)&&isfinite(v[i].y)&&v[i].depth==0&&v[i].reciprocal_w>0&&v[i].rgba[3]==255);}
 for(size_t i=0;i<ni;i++)assert(idx[i]<n);
 if(!packets&&!sweep){memcpy(first,v,sizeof first);assert(v[0].rgba[0]==60&&v[0].rgba[1]==60&&v[0].rgba[2]==60);}
 if(!sweep)check_marked(v,idx,ni);
 ++packets;return 1;
}
int main(void){
 uint32_t rec=0x1000,payload=0x3000,tr=0x4000,cam=0x5000;
 put(rec+0x14,payload);put(rec+0x18,tr);put(payload-12,0x2e0d9345);put(0x541d60,cam);
 uint16_t shape[]={539,157,245,89};memcpy(memory+payload+8,shape,8);
 int16_t identity[]={16384,0,0,0,16384,0,0,0,16384};memcpy(memory+tr,identity,18);memcpy(memory+0x53dea4,identity,18);
 int32_t origin[]={0,200,3800};memcpy(memory+tr+0x16,origin,12);uint16_t scale=256;memcpy(memory+tr+0x4a,&scale,2);
 int16_t focal[]={2686,2686};memcpy(memory+0x53e05c,focal,4);put(0x5429d0,1600);put(0x5429d4,1000);memset(memory+0x20003,15,3);
 memcpy(before,memory,sizeof memory);
 unsetenv("GP_COCKPIT_EXTENSION");assert(gp_cockpit_extension_enabled());gp_cockpit_extension_draw(rec);assert(packets==6);gp_cockpit_extension_finish(tr);assert(packets==10);
 packets=0;setenv("GP_COCKPIT_EXTENSION","0",1);assert(!gp_cockpit_extension_enabled());gp_cockpit_extension_draw(rec);gp_cockpit_extension_finish(tr);assert(!packets);
 setenv("GP_COCKPIT_EXTENSION","1",1);gp_cockpit_extension_draw(rec);assert(packets==6);gp_cockpit_extension_finish(tr);assert(packets==10);
 /* The added brace starts at the original end, extends beyond 16:10 at
  * horizontal FOV100, and uses the original side component geometry. */
 assert(first[0].x>2500&&first[0].x<2600&&first[0].y>1300&&first[0].y<1400);
 assert(first[2].x>3200&&first[3].x>3200);
 assert(!memcmp(before,memory,sizeof memory));
 packets=0;put(payload-12,0x2e134505);gp_cockpit_extension_draw(rec);assert(packets==6);gp_cockpit_extension_finish(tr);assert(packets==10);
 packets=0;put(payload-12,0x2e0a8d85);gp_cockpit_extension_draw(rec);assert(!packets);
 put(payload-12,0x2e0d9345);active=0;assert(!gp_cockpit_extension_enabled());gp_cockpit_extension_draw(rec);gp_cockpit_extension_finish(tr);assert(!packets);active=1;
 phase=GP_RENDER_FRONTEND;assert(!gp_cockpit_extension_enabled());gp_cockpit_extension_draw(rec);gp_cockpit_extension_finish(tr);assert(!packets);phase=GP_RENDER_GAME;
 /* Sweep through the near plane, including completely behind-camera poses;
  * ASan also bounds clipped quads and triangle indices. */
 unsigned poses=0;sweep=1;for(int z=-15000;z<=15000;z+=37){put(tr+0x1e,(uint32_t)z);packets=0;gp_cockpit_extension_draw(rec);gp_cockpit_extension_finish(tr);assert(packets<=10);poses++;}
 gp_cockpit_extension_draw(UINT32_MAX-2);gp_cockpit_extension_draw(0);
 puts("PASS: both interior variants, FOV100 edge coverage, original-memory preservation, default-on/opt-out/front-end/exterior gates, six marked regions only, bounded near-plane sweep");printf("poses=%u\n",poses);
}
