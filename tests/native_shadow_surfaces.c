#include "shadows/native_shadow_surfaces.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static gp_render_vertex vertex(const gp_native_shadow_camera *c,double x,double y,double z){
    double world[3]={x-c->position[0],y-c->position[1],z-c->position[2]},q[3]={0};
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)q[i]+=world[j]*c->matrix[j*3+i]/16384.;
    return (gp_render_vertex){.x=c->view.origin_x+c->focal_x*q[0]/q[2]/2,
        .y=c->view.origin_y-c->focal_y*q[1]/q[2]/2,.depth=1-16/q[2],.reciprocal_w=16/q[2]};
}
static void plane(gp_native_shadow_surfaces *s,const gp_native_shadow_camera *c,double y,double slope){
    gp_render_vertex v[]={vertex(c,-1000,y-1000*slope,-1000),vertex(c,1000,y+1000*slope,-1000),
        vertex(c,1000,y+1000*slope,1000),vertex(c,-1000,y-1000*slope,1000)};
    uint32_t idx[]={0,1,2,0,2,3};gp_native_shadow_surfaces_add(s,v,4,idx,6);
}
int main(void){
    gp_native_shadow_surfaces *s=gp_native_shadow_surfaces_create();assert(s);
    gp_native_shadow_camera c={.position={0,1000,0},.matrix={8192,0,0,0,0,-16384,0,12288,0},
        .view={.origin_x=100,.origin_y=100},.focal_x=200,.focal_y=200};
    int32_t caster[]={0,500,0},ray[]={0,1000,0};GPShadowReceiverHit hit;
    gp_native_shadow_surfaces_begin(s,&c,caster,250);
    plane(s,&c,0,0);plane(s,&c,500,0); /* Caster is above the receiving ceiling. */
    assert(gp_native_shadow_surfaces_count(s)==2);
    assert(gp_native_shadow_surfaces_query(s,ray,2000,&hit)&&hit.y==0&&hit.normal[1]==16384);
    GPShadowMask mask={.x=-8192,.z=-8192};
    for(unsigned i=0;i<65*65;i++)mask.alpha[i]=255;
    GPShadowReceiverTriangle triangles[4096];size_t count=0;
    assert(gp_native_shadow_surfaces_mesh(s,&mask,250,triangles,4096,&count)&&count>0);
    double area=0;
    for(size_t i=0;i<count;i++){
        const int32_t *a=triangles[i].v[0].xyz,*b=triangles[i].v[1].xyz,*d=triangles[i].v[2].xyz;
        area+=fabs(((double)b[0]-a[0])*(d[2]-a[2])-((double)b[2]-a[2])*(d[0]-a[0]))/2;
        for(unsigned j=0;j<3;j++)assert(triangles[i].v[j].xyz[1]==2&&triangles[i].v[j].alpha==250);
    }
    assert(fabs(area-4000000)<1); /* No missing bands at mask cells/triangle joins. */
    assert(!gp_native_shadow_surfaces_mesh(s,&mask,250,triangles,1,&count)&&count==0);
    plane(s,&c,100,.1);ray[0]=500;
    assert(gp_native_shadow_surfaces_query(s,ray,2000,&hit)&&hit.y==150);
    assert(!gp_native_shadow_surfaces_query(s,ray,500,&hit));
    ray[0]=2000;assert(!gp_native_shadow_surfaces_query(s,ray,2000,&hit));
    gp_native_shadow_surfaces_begin(s,&c,caster,250);
    assert(!gp_native_shadow_surfaces_count(s));
    /* A steep building bevel (80.5 degrees) used to be rejected at 60. */
    c.position[1]=10000;
    gp_native_shadow_surfaces_begin(s,&c,caster,7000);
    plane(s,&c,0,6);
    assert(gp_native_shadow_surfaces_count(s)==2);
    assert(gp_native_shadow_surfaces_mesh(s,&mask,250,triangles,4096,&count)&&count>0);
    for(size_t i=0;i<count;i++)for(unsigned j=0;j<3;j++)
        assert(abs(triangles[i].v[j].xyz[1]-2-6*triangles[i].v[j].xyz[0])<=4);
    gp_native_shadow_surfaces_begin(s,&c,caster,7000);
    gp_render_vertex wall[]={vertex(&c,100,-1000,-1000),vertex(&c,100,1000,-1000),
        vertex(&c,100,1000,1000),vertex(&c,100,-1000,1000)};
    const uint32_t wi[]={0,1,2,0,2,3};
    gp_native_shadow_surfaces_add(s,wall,4,wi,6);
    assert(gp_native_shadow_surfaces_count(s)==0); /* Downward rays are parallel. */
    gp_native_shadow_surfaces_begin(s,&c,caster,250);
    for(unsigned i=0;i<2049;i++)plane(s,&c,0,0);
    ray[0]=0;assert(!gp_native_shadow_surfaces_query(s,ray,2000,&hit));
    gp_native_shadow_surfaces_destroy(s);
    puts("Rendered receiver planes, scaled inverse camera, slope, caster exclusion and bounded overflow pass");
}
