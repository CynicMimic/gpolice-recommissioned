/* Minimal model-space cockpit additions. Enabled by default; GP_COCKPIT_EXTENSION=0 provides a diagnostic opt-out. */
#include "cockpit_extension.h"
#include "render/engine_geometry.h"
#include "render/engine_live_material.h"
#include "win32hle.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "cockpit_extension_data.inc"
static int read_bytes(uint32_t a,void *p,size_t n){return a&&a<=UINT32_MAX-n&&hle_vm_read(a,p,n);}
static uint32_t word(uint32_t a){uint32_t v=0;read_bytes(a,&v,4);return v;}
typedef struct {double p[3];} Point;
static unsigned clip(const Point *in,unsigned n,Point *out,double plane,int greater){
 unsigned count=0;for(unsigned i=0;i<n;i++){
  Point a=in[i],b=in[(i+1)%n];int ia=greater?a.p[2]>=plane:a.p[2]<=plane,ib=greater?b.p[2]>=plane:b.p[2]<=plane;
  if(ia)out[count++]=a;
  if(ia!=ib){double t=(plane-a.p[2])/(b.p[2]-a.p[2]);Point p;
   for(unsigned k=0;k<3;k++)p.p[k]=a.p[k]+t*(b.p[k]-a.p[k]);p.p[2]=plane;out[count++]=p;}
 }return count;
}
int gp_cockpit_extension_enabled(void){
 const char *enabled=getenv("GP_COCKPIT_EXTENSION");gp_render_phase phase;
 return (!enabled||!strcmp(enabled,"1"))&&gp_native_engine_active()&&gp_native_engine_phase(&phase)&&phase==GP_RENDER_GAME;
}
static void draw_facets(uint32_t tr,unsigned start,unsigned end);
void gp_cockpit_extension_draw(uint32_t record){
 if(!record||record>UINT32_MAX-0x1cu)return;
 uint32_t payload=word(record+0x14),loc=payload>40?word(payload-12):0;
 /* Both original ship tables select these two identical interior variants.
  * The archived exterior hulls and shadows cannot enter this branch. Every
  * drawn model passes here, so the location is tested before the switch and
  * phase (9 December 2026): both tests only read, and getenv per model cost
  * more than the reads with High traffic. */
 if(loc!=0x2e0d9345u&&loc!=0x2e134505u)return;
 if(!gp_cockpit_extension_enabled())return;
 if(payload>UINT32_MAX-16u)return;
 uint16_t shape[4];if(!read_bytes(payload+8,shape,sizeof shape)||shape[0]!=539||shape[1]!=157||shape[2]!=245||shape[3]!=89)return;
 /* Braces and sills stay behind the original centre instruments. */
 draw_facets(word(record+0x18),0,6);
}
/* The original bottom piece contains a stepped lip. Close the two console
 * openings after that piece, so its old edge cannot cut notches into the fill.
 * Called only at the complete cockpit submission seam in sub_00450400. */
void gp_cockpit_extension_finish(uint32_t transform){
 if(gp_cockpit_extension_enabled())draw_facets(transform,6,sizeof facets/sizeof *facets);
}
static void draw_facets(uint32_t tr,unsigned start,unsigned end){
 gp_engine_view view;if(!gp_native_engine_view(&view))return;
 uint32_t cam=word(0x541d60);
 if(tr>UINT32_MAX-0x4cu||cam>UINT32_MAX-0x22u)return;
 int16_t basis[9],matrix[9],focal[2];int32_t origin[3],position[3];uint16_t scale;
 if(!read_bytes(tr,basis,18)||!read_bytes(tr+0x16,origin,12)||!read_bytes(tr+0x4a,&scale,2)||
    !read_bytes(cam+0x16,position,12)||!read_bytes(0x53dea4,matrix,18)||!read_bytes(0x53e05c,focal,4)||!scale||focal[0]<=0||focal[1]<=0)return;
 int32_t ox=(int32_t)word(0x5429d0),oy=(int32_t)word(0x5429d4);
 const gp_render_material material={.blend=GP_BLEND_OFF,.flat_shading=1};
 for(unsigned i=start;i<end;i++){
  const struct Facet *f=&facets[i];Point a[4],b[6],c[8];
  for(unsigned j=0;j<f->n;j++){
   double world[3];for(unsigned k=0;k<3;k++){
    world[k]=origin[k];for(unsigned q=0;q<3;q++)world[k]+=f->v[j][q]*scale/256.*basis[q*3+k]/16384.;}
   for(unsigned k=0;k<3;k++){a[j].p[k]=0;for(unsigned q=0;q<3;q++)a[j].p[k]+=(world[q]-position[q])*matrix[q*3+k]/16384.;}
  }
  unsigned n=clip(a,f->n,b,view.near_depth*16.,1);if(n<3)continue;
  n=clip(b,n,c,view.far_depth*16.,0);if(n<3||n>6)continue;
  gp_render_vertex verts[6]={0};uint32_t indices[12];unsigned ni=0;
  uint8_t rgb[3];memcpy(rgb,f->rgb,3);

  for(unsigned j=0;j<n;j++){
   double z=c[j].p[2];verts[j].x=(float)(ox+focal[0]*c[j].p[0]/z/2.);verts[j].y=(float)(oy-focal[1]*c[j].p[1]/z/2.);
   verts[j].depth=0;verts[j].reciprocal_w=(float)(16./z);memcpy(verts[j].rgba,rgb,3);verts[j].rgba[3]=255;
  }
  for(unsigned j=1;j+1<n;j++){indices[ni++]=0;indices[ni++]=j;indices[ni++]=j+1;}
  const uint8_t fog[3]={0};
  gp_native_material_cockpit_draw(0,0,verts,n,indices,ni);
  if(!gp_render_draw_material(&material,0,verts,n,indices,ni,1,fog)){fprintf(stderr,"[cockpit-extension] %s\n",gp_render_error());abort();}
 }
}
