#include "shadows/native_shadow_surfaces.h"
#include "reference/shadow_surfaces_before_opt.h"
#include "shadows/vehicle_sources.c"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
int reference_silhouette_build(GPShadowSilhouette *,const double (*)[3],unsigned,
    const uint16_t (*)[3],unsigned,const int32_t [3],const int16_t [9]);
void shadow_frame_replay(const gp_vehicle_source *,size_t);
static gp_native_shadow_camera camera={.position={0,300000,0},
    .matrix={16384,0,0,0,0,-16384,0,16384,0},
    .focal_x=1920,.focal_y=1920,.view={.origin_x=1600,.origin_y=1000}};
static gp_native_shadow_surfaces *scene,*player;
static reference_surfaces *old_scene,*old_player;
static gp_render_vertex vertex(double x,double y,double z){
    double depth=camera.position[1]-y;
    return (gp_render_vertex){.x=camera.view.origin_x+camera.focal_x*x/depth/2,
        .y=camera.view.origin_y-camera.focal_y*z/depth/2,.reciprocal_w=16/depth};
}
static void face(double x,double z,double size,double y,double slope){
    gp_render_vertex v[]={vertex(x,y,z),vertex(x+size,y+slope,z),
        vertex(x+size,y+slope,z+size),vertex(x,y,z+size)};
    const uint32_t idx[]={0,1,2,0,2,3};
    gp_native_shadow_surfaces_add_pair(scene,player,v,4,idx,6);
    reference_surfaces_add(old_scene,v,4,idx,6);reference_surfaces_add(old_player,v,4,idx,6);
}
static void begin(void){
    const int32_t origin[]={0,5000,0};
    gp_native_shadow_surfaces_begin_scene(scene,&camera);reference_surfaces_begin_scene(old_scene,&camera);
    gp_native_shadow_surfaces_begin(player,&camera,origin,5000);reference_surfaces_begin(old_player,&camera,origin,5000);
}
static void same(const GPShadowReceiverTriangle *a,const GPShadowReceiverTriangle *b,size_t n){
    for(size_t i=0;i<n;i++)for(unsigned j=0;j<3;j++){
        assert(!memcmp(a[i].v[j].xyz,b[i].v[j].xyz,sizeof a[i].v[j].xyz));
        assert(a[i].v[j].alpha==b[i].v[j].alpha);
    }
}
int main(void){
    scene=gp_native_shadow_surfaces_create_scene();player=gp_native_shadow_surfaces_create();
    old_scene=reference_surfaces_create_scene();old_player=reference_surfaces_create();
    assert(scene&&player&&old_scene&&old_player);begin();
    clock_t start=clock();
    for(int z=-24;z<24;z++)for(int x=-24;x<24;x++)face(x*8192,z*8192,8192,(x%3)*500,300*(z%3));
    /* Giant receivers use the index's global list; negative cells, seams,
     * stacked heights and steep slopes must retain original order. */
    face(-200000,-200000,400000,-4000,100);
    face(-8192,-8192,16384,8000,1000);face(-2048,-2048,4096,-1000,24000);
    assert(gp_native_shadow_surfaces_count(scene)==reference_surfaces_count(old_scene));
    assert(gp_native_shadow_surfaces_count(player)==reference_surfaces_count(old_player));
    gp_native_shadow_surfaces_index(scene);
    GPShadowSilhouette *a=malloc(sizeof *a),*b=malloc(sizeof *b);assert(a&&b);
    GPShadowReceiverTriangle *out=malloc(4096*sizeof *out),*ref=malloc(4096*sizeof *ref);assert(out&&ref);
    const int16_t poses[][9]={{16384,0,0,0,16384,0,0,0,16384},
        {11585,8192,-8192,0,11585,11585,11585,-8192,8192},
        {0,0,-16384,0,16384,0,16384,0,0}};
    unsigned checked=0;clock_t old_build=0,new_build=0,old_receive=0,new_receive=0;
    for(size_t i=0;i<sizeof sources/sizeof *sources;i++){
        const gp_vehicle_source *s=&sources[i];int seen=0;
        for(size_t j=0;j<i;j++)if(sources[j].vertices==s->vertices)seen=1;
        if(seen)continue;
        for(unsigned pose=0;pose<3;pose++){
            int32_t origin[]={((int)i%5-2)*8192,30000,((int)i%7-3)*8192};
            clock_t t=clock();int ok=reference_silhouette_build(b,s->vertices,s->nv,s->triangles,s->nt,origin,poses[pose]);old_build+=clock()-t;
            t=clock();int actual=gp_shadow_silhouette_build(a,s->vertices,s->nv,s->triangles,s->nt,origin,poses[pose]);new_build+=clock()-t;
            assert(actual==ok&&a->count==b->count);
            assert(!memcmp(a->pieces,b->pieces,a->count*sizeof *a->pieces));
            for(unsigned height=0;height<2;height++){
                size_t n=0,m=0;double ceiling=height?20000:500;
                t=clock();ok=reference_surfaces_receive(old_scene,b,ceiling,250,ref,4096,&m);old_receive+=clock()-t;
                t=clock();actual=gp_native_shadow_surfaces_receive(scene,a,ceiling,250,out,4096,&n);new_receive+=clock()-t;
                assert(ok==actual&&n==m);if(ok)same(out,ref,n);
                if(ok&&m){
                    double x0=INFINITY,x1=-INFINITY,z0=INFINITY,z1=-INFINITY;
                    for(size_t k=0;k<b->count;k++)for(unsigned j=0;j<4;j++){
                        x0=fmin(x0,b->pieces[k].p[j][0]);x1=fmax(x1,b->pieces[k].p[j][0]);
                        z0=fmin(z0,b->pieces[k].p[j][1]);z1=fmax(z1,b->pieces[k].p[j][1]);
                    }
                    assert(gp_native_shadow_surfaces_overlap(scene,x0,x1,z0,z1,ceiling));
                }
                ok=reference_surfaces_silhouette(old_player,b,250,ref,4096,&m);
                actual=gp_native_shadow_surfaces_silhouette(player,a,250,out,4096,&n);
                assert(ok==actual&&n==m);if(ok)same(out,ref,n);
                checked++;
            }
        }
    }
    /* Late append invalidates the index; a huge query falls back to scanning. */
    face(0,0,4096,0,200);a->count=1;
    a->pieces[0]=(GPShadowTrapezoid){{{-200000,-200000},{200000,-200000},{200000,200000},{-200000,200000}}};
    for(unsigned indexed=0;indexed<2;indexed++){
        if(indexed)gp_native_shadow_surfaces_index(scene);
        size_t n,m;int ok=reference_surfaces_receive(old_scene,a,50000,250,ref,4096,&m);
        int actual=gp_native_shadow_surfaces_receive(scene,a,50000,250,out,4096,&n);
        assert(ok==actual&&n==m);if(ok)same(out,ref,n);
    }
    /* Exhaust the optional cell-reference budget: original scan still works. */
    begin();for(unsigned i=0;i<5000;i++)face(-20000,-20000,40000,0,0);
    gp_native_shadow_surfaces_index(scene);a->count=1;
    a->pieces[0]=(GPShadowTrapezoid){{{-100,-100},{100,-100},{100,100},{-100,100}}};
    size_t n,m;assert(reference_surfaces_receive(old_scene,a,2000,250,ref,4096,&m)==
        gp_native_shadow_surfaces_receive(scene,a,2000,250,out,4096,&n));assert(n==m);
    gp_native_shadow_surfaces_destroy(scene);gp_native_shadow_surfaces_destroy(player);
    reference_surfaces_destroy(old_scene);reference_surfaces_destroy(old_player);
    free(a);free(b);free(out);free(ref);
    printf("Exact pre-optimization equivalence: %u model/pose/height cases; shared capture, indexed queries, seams, large faces, late append and overflow.\n",checked);
    printf("CPU ms: build %.3f -> %.3f; receive %.3f -> %.3f; fixture %.3f\n",
        1000.*old_build/CLOCKS_PER_SEC,1000.*new_build/CLOCKS_PER_SEC,
        1000.*old_receive/CLOCKS_PER_SEC,1000.*new_receive/CLOCKS_PER_SEC,1000.*(clock()-start)/CLOCKS_PER_SEC);
    shadow_frame_replay(sources,sizeof sources/sizeof *sources);
}
