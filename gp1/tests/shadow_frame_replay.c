#include "shadows/vehicle_shadows.h"
#include "reference/vehicle_before_opt.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
struct gp_native_shadow_mesh {GPShadowReceiverTriangle triangles[4096];size_t count;};
static uint64_t digest;static size_t projected,frame_triangles;
gp_native_shadow_mesh *gp_native_shadow_mesh_create(void){return calloc(1,sizeof(gp_native_shadow_mesh));}
void gp_native_shadow_mesh_destroy(gp_native_shadow_mesh *m){free(m);}
size_t gp_native_shadow_mesh_count(const gp_native_shadow_mesh *m){return m->count;}
int gp_native_shadow_mesh_receive_shape(gp_native_shadow_mesh *m,const gp_native_shadow_surfaces *s,
    const GPShadowSilhouette *shape,double ceiling,unsigned opacity){
    return gp_native_shadow_surfaces_receive_first(s,shape,ceiling,opacity,m->triangles,4096,&m->count);
}
int reference_mesh_receive_shape(gp_native_shadow_mesh *m,const reference_surfaces *s,
    const GPShadowSilhouette *shape,double ceiling,unsigned opacity){
    return reference_surfaces_receive(s,shape,ceiling,opacity,m->triangles,4096,&m->count);
}
gp_native_shadow_geometry *gp_native_shadow_geometry_create(void){return malloc(1);}
void gp_native_shadow_geometry_destroy(gp_native_shadow_geometry *g){free(g);}
static void hash(const void *data,size_t bytes){
    const unsigned char *p=data;for(size_t i=0;i<bytes;i++){digest^=p[i];digest*=UINT64_C(1099511628211);}
}
int gp_native_shadow_project_mesh(gp_native_shadow_geometry *g,const gp_native_shadow_mesh *m,
    const gp_native_shadow_camera *camera){
    (void)g;(void)camera;projected=m->count;frame_triangles+=m->count;hash(&m->count,sizeof m->count);
    for(size_t i=0;i<m->count;i++)for(unsigned j=0;j<3;j++){
        hash(m->triangles[i].v[j].xyz,sizeof m->triangles[i].v[j].xyz);
        hash(&m->triangles[i].v[j].alpha,1);
    }
    return 1;
}
size_t gp_native_shadow_index_count(const gp_native_shadow_geometry *g){(void)g;return projected*3;}
int gp_native_shadow_submit(const gp_native_shadow_geometry *g){(void)g;return 1;}
void shadow_frame_replay(const gp_vehicle_source *sources,size_t count){
    const gp_vehicle_source *selected[36];unsigned used=0;
    for(size_t i=0;i<count&&used<36;i++){
        int seen=0;for(unsigned j=0;j<used;j++)if(selected[j]->vertices==sources[i].vertices)seen=1;
        if(!seen)selected[used++]=&sources[i];
    }
    assert(used==36);
    enum { FACES=5000,FRAMES=60 };
    gp_render_vertex (*faces)[4]=calloc(FACES,sizeof *faces);assert(faces);
    for(unsigned i=0;i<FACES;i++){
        double x=((int)(i%100)-50)*8192,z=((int)(i/100)-25)*8192;
        const double p[4][2]={{x,z},{x+8192,z},{x+8192,z+8192},{x,z+8192}};
        for(unsigned j=0;j<4;j++)faces[i][j]=(gp_render_vertex){
            .x=1600+1920*p[j][0]/300000/2,.y=1000-1920*p[j][1]/300000/2,.reciprocal_w=16./300000};
    }
    const uint32_t indices[]={0,1,2,0,2,3};
    const gp_native_shadow_camera camera={.position={0,300000,0},.matrix={16384,0,0,0,0,-16384,0,16384,0},
        .focal_x=1920,.focal_y=1920,.view={.origin_x=1600,.origin_y=1000}};
    const int16_t poses[][9]={{16384,0,0,0,16384,0,0,0,16384},{0,0,-16384,0,16384,0,16384,0,0},
        {11585,8192,-8192,0,11585,11585,11585,-8192,8192}};
    gp_vehicle_shadows *new=gp_vehicle_shadows_create();reference_vehicle_shadows *old=reference_vehicle_shadows_create();
    gp_native_shadow_surfaces *np=gp_native_shadow_surfaces_create();reference_surfaces *op=reference_surfaces_create();
    assert(new&&old&&np&&op);uint64_t expected[FRAMES];double elapsed[2];
    for(unsigned version=0;version<2;version++){
        clock_t start=clock();
        for(unsigned frame=0;frame<FRAMES;frame++){
            digest=UINT64_C(1469598103934665603);frame_triangles=0;
            const int32_t player[]={0,5000,0};
            if(version){gp_vehicle_shadows_begin(new);gp_vehicle_shadows_camera(new,&camera);gp_native_shadow_surfaces_begin(np,&camera,player,5000);}
            else{reference_vehicle_shadows_begin(old);reference_vehicle_shadows_camera(old,&camera);reference_surfaces_begin(op,&camera,player,5000);}
            for(unsigned face=0;face<FACES;face++){
                if(version)gp_vehicle_shadows_surface_pair(new,np,faces[face],4,indices,6);
                else{reference_vehicle_shadows_surface(old,faces[face],4,indices,6);reference_surfaces_add(op,faces[face],4,indices,6);}
            }
            for(unsigned i=0;i<used;i++){
                const int32_t origin[]={((int)i-18)*8192+(int)frame*32,30000,((int)(i%7)-3)*8192};
                const int16_t *basis=poses[(i/2+frame/6)%3];
                /* Every second model shares an exact source/pose with another
                 * instance; no quantization or skipped orientation updates. */
                const gp_vehicle_source *source=selected[i/2];
                if(version)assert(gp_vehicle_shadows_add(new,i+1,source,origin,basis,256));
                else assert(reference_vehicle_shadows_add(old,i+1,source,origin,basis,256));
            }
            if(version){assert(gp_vehicle_shadows_submit(new,250,0));assert(digest==expected[frame]);}
            else{assert(reference_vehicle_shadows_submit(old,250,0));expected[frame]=digest;}
            assert(frame_triangles>0);
        }
        elapsed[version]=1000.*(clock()-start)/CLOCKS_PER_SEC/FRAMES;
    }
    gp_vehicle_shadows_destroy(new);reference_vehicle_shadows_destroy(old);
    gp_native_shadow_surfaces_destroy(np);reference_surfaces_destroy(op);free(faces);
    printf("Identical full vehicle output across %d replayed frames, 36 casters, 10000 receivers. CPU ms/frame: %.3f -> %.3f (%.1f%% reduction)\n",
        FRAMES,elapsed[0],elapsed[1],100*(1-elapsed[1]/elapsed[0]));
}
