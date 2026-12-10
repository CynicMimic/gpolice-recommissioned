#include "shadows/native_shadow_surfaces.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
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
/* Paired unprojection must equal the one-vertex path bit for bit, including
 * rejected vertices: random cameras and vertices, plus special values. */
static uint64_t rng=0x9e3779b97f4a7c15ull;
static uint32_t next(void){rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return (uint32_t)(rng>>16);}
static float uniform(float low,float high){return low+(high-low)*(float)(next()&0xffffff)/16777216.f;}
static void paired_unprojection(void){
    static gp_render_vertex v[4099];size_t checked=0,kept=0;
    const float special[]={0.f,-0.f,-1.f,INFINITY,-INFINITY,NAN,1e-38f,1e-45f,3e38f,1e-7f};
    for(unsigned camera=0;camera<300;camera++){
        gp_native_shadow_camera c={.position={(int32_t)(next()%0x800000)-0x400000,(int32_t)(next()%40000)-20000,
            (int32_t)(next()%0x800000)-0x400000},.view={.origin_x=(int)(next()%1000),.origin_y=(int)(next()%800)},
            .focal_x=(int16_t)(50+next()%3000),.focal_y=(int16_t)(50+next()%3000)};
        for(unsigned i=0;i<9;i++)c.matrix[i]=(int16_t)((int)(next()%32768)-16384);
        for(size_t i=0;i<sizeof v/sizeof *v;i++){
            v[i].x=uniform(-4000,6000);v[i].y=uniform(-4000,6000);v[i].depth=uniform(0,1);
            unsigned kind=next()%16;
            v[i].reciprocal_w=kind<3?special[next()%10]:kind<15?uniform(1e-3f,2.f):uniform(-1e-3f,1e-3f);
            if(next()%64==0)v[i].x=next()%2?INFINITY:NAN;
        }
        size_t differ=gp_native_shadow_surfaces_unproject_check(&c,v,sizeof v/sizeof *v,&kept);
        if(differ==(size_t)-1)continue; /* singular camera matrix */
        assert(differ==0);checked+=sizeof v/sizeof *v;
    }
    assert(checked>100000&&kept>checked/2);
    printf("paired unprojection %s: %zu vertices identical, %zu of them usable\n",
        gp_native_shadow_surfaces_unproject_paired()?"active":"inactive",checked,kept);
}
int main(void){
    paired_unprojection();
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
