#include "shadows/native_shadow_surfaces.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static const gp_native_shadow_camera camera={.position={0,10000,0},
    .matrix={16384,0,0,0,0,-16384,0,16384,0},.focal_x=200,.focal_y=200,
    .view={.origin_x=100,.origin_y=100}};
static gp_native_shadow_surfaces *scene;
static GPShadowSilhouette *shape;
static GPShadowReceiverTriangle output[4096];
static size_t count;
static gp_render_vertex vertex(double x,double y,double z){
    double depth=10000-y;
    return (gp_render_vertex){.x=100+100*x/depth,.y=100-100*z/depth,.reciprocal_w=16/depth};
}
static void plane(double x0,double x1,double z0,double z1,double y,double slope,uint32_t owner){
    gp_render_vertex v[]={vertex(x0,y+slope*x0,z0),vertex(x1,y+slope*x1,z0),
        vertex(x1,y+slope*x1,z1),vertex(x0,y+slope*x0,z1)};
    const uint32_t idx[]={0,1,2,0,2,3};
    gp_native_shadow_surfaces_owner(scene,owner);
    gp_native_shadow_surfaces_add(scene,v,4,idx,6);
}
static void begin(void){gp_native_shadow_surfaces_begin_scene(scene,&camera);}
static void receive(double ceiling,uint32_t owner){
    gp_native_shadow_surfaces_exclude(scene,owner);gp_native_shadow_surfaces_index(scene);
    assert(gp_native_shadow_surfaces_receive_first(scene,shape,ceiling,250,output,4096,&count));
}
static double area_at(int height){
    double area=0;
    for(size_t i=0;i<count;i++){
        const int32_t *a=output[i].v[0].xyz,*b=output[i].v[1].xyz,*c=output[i].v[2].xyz;
        for(unsigned j=0;j<3;j++)assert(output[i].v[j].alpha==250);
        if(height>=0&&(a[1]!=height||b[1]!=height||c[1]!=height))continue;
        area+=fabs(((double)b[0]-a[0])*(c[2]-a[2])-((double)b[2]-a[2])*(c[0]-a[0]))*.5;
    }
    return area;
}
static void close_to(double actual,double expected){
    if(fabs(actual-expected)>4){fprintf(stderr,"area %.3f expected %.3f\n",actual,expected);abort();}
}
int main(void){
    scene=gp_native_shadow_surfaces_create_scene();shape=calloc(1,sizeof *shape);assert(scene&&shape);
    shape->count=1;shape->pieces[0]=(GPShadowTrapezoid){{{-100,-100},{100,-100},{100,100},{-100,100}}};
    /* A small vehicle and a large vehicle are both receivers; each blocks the
     * portion of road below it. Same-owner body/attachments do not self-shadow. */
    for(unsigned size=10;size<=80;size*=2){
        begin();plane(-100,100,-100,100,0,0,0);
        plane(-(double)size,size,-(double)size,size,200,0,42);
        receive(500,17);close_to(area_at(202),4*size*size);
        close_to(area_at(2),40000-4*size*size);close_to(area_at(-1),40000);
        receive(500,42);close_to(area_at(2),40000);close_to(area_at(202),0);
    }
    /* A partial roof covers a lower roof, which covers the ground, independent
     * of packet ordering. No duplicate projection through the upper geometry. */
    for(unsigned order=0;order<2;order++){
        begin();
        if(order)plane(-100,0,-100,100,400,0,0);
        plane(-100,100,-100,100,0,0,0);plane(-50,50,-100,100,200,0,0);
        if(!order)plane(-100,0,-100,100,400,0,0);
        receive(600,17);close_to(area_at(402),20000);close_to(area_at(202),10000);
        close_to(area_at(2),10000);close_to(area_at(-1),40000);
        /* A roof above the caster cannot intercept its downward ray. */
        receive(300,17);close_to(area_at(402),0);close_to(area_at(202),20000);
        close_to(area_at(2),20000);
    }
    /* Sloping receiver crossing the ground: only the higher half receives.
     * One world unit of coplanar tolerance leaves at most a narrow seam. */
    begin();plane(-100,100,-100,100,0,0,0);plane(-100,100,-100,100,0,1,0);
    receive(500,17);assert(fabs(area_at(-1)-40000)<500);
    for(size_t i=0;i<count;i++){
        double x=0,y=0;for(unsigned j=0;j<3;j++){x+=output[i].v[j].xyz[0]/3.;y+=output[i].v[j].xyz[1]/3.;}
        assert(y>=fmax(0,x)+.5&&y<=fmax(0,x)+3.5);
    }
    /* An inclined roof straddling the caster ceiling blocks only its lower
     * portion. A point above the ceiling is not an occluder. */
    begin();plane(-100,100,-100,100,0,0,0);plane(-100,100,-100,100,300,2,0);
    receive(301,17);assert(fabs(area_at(2)-20000)<300);
    /* Moving receiving vehicles must leave no retained faces next frame. */
    begin();plane(-100,100,-100,100,0,0,0);plane(200,250,200,250,200,0,42);
    receive(500,17);close_to(area_at(2),40000);
    /* Index path with unrelated receiving geometry and negative cells. */
    for(int i=0;i<200;i++)plane(1000+i*100,1050+i*100,-2000,-1950,0,0,0);
    receive(500,17);close_to(area_at(2),40000);
    size_t n=999;assert(!gp_native_shadow_surfaces_receive_first(scene,shape,500,250,output,1,&n)&&n==0);
    gp_native_shadow_surfaces_destroy(scene);free(shape);
    puts("First-hit roofs, partial/stacked/sloping blockers, small/large vehicle receivers, ownership, motion, index and bounded output pass");
}
