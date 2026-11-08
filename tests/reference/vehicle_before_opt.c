/* Frozen c2ecca2 oracle: only symbols/includes renamed for side-by-side tests. */
/* Frozen c2ecca2 vehicle pipeline for deterministic frame replay. */
#include "vehicle_before_opt.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { CASTERS=256, SOURCE_VERTICES=512 };
typedef struct {
    uint32_t identity;
    uint64_t frame;
    const gp_vehicle_source *source;
    int32_t origin[3];
    int16_t basis[9];
    uint16_t scale;
    GPShadowTrapezoid *pieces;
    size_t count;
    double floor;
    int valid,reported;
} Caster;
struct reference_vehicle_shadows {
    Caster casters[CASTERS];
    GPShadowSilhouette scratch;
    reference_surfaces *surfaces;
    gp_native_shadow_mesh *mesh;
    gp_native_shadow_geometry *geometry;
    gp_native_shadow_camera camera;
    uint64_t frame;
    unsigned submitted,failed,overflow;
    int camera_ready;
};
reference_vehicle_shadows *reference_vehicle_shadows_create(void){
    reference_vehicle_shadows *s=calloc(1,sizeof *s);
    if(!s)return NULL;
    s->surfaces=reference_surfaces_create_scene();
    s->mesh=gp_native_shadow_mesh_create();
    s->geometry=gp_native_shadow_geometry_create();
    if(!s->surfaces||!s->mesh||!s->geometry){reference_vehicle_shadows_destroy(s);return NULL;}
    return s;
}
void reference_vehicle_shadows_destroy(reference_vehicle_shadows *s){
    if(!s)return;
    for(unsigned i=0;i<CASTERS;i++)free(s->casters[i].pieces);
    reference_surfaces_destroy(s->surfaces);
    gp_native_shadow_mesh_destroy(s->mesh);
    gp_native_shadow_geometry_destroy(s->geometry);free(s);
}
void reference_vehicle_shadows_begin(reference_vehicle_shadows *s){
    if(!s)return;
    s->frame++;s->camera_ready=0;s->submitted=s->failed=s->overflow=0;
}
void reference_vehicle_shadows_camera(reference_vehicle_shadows *s,const gp_native_shadow_camera *camera){
    if(!s||s->camera_ready||!camera)return;
    s->camera=*camera;s->camera_ready=1;
    reference_surfaces_begin_scene(s->surfaces,camera);
}
int reference_vehicle_shadows_add(reference_vehicle_shadows *s,uint32_t identity,const gp_vehicle_source *source,
    const int32_t origin[3],const int16_t basis[9],uint16_t scale){
    if(!s||!identity||!source||!origin||!basis||!scale||source->nv>SOURCE_VERTICES)return 0;
    Caster *c=NULL,*oldest=NULL;
    for(unsigned i=0;i<CASTERS;i++){
        Caster *candidate=&s->casters[i];
        if(candidate->identity==identity){c=candidate;break;}
        if(candidate->frame!=s->frame&&(!oldest||candidate->frame<oldest->frame))oldest=candidate;
    }
    if(!c)c=oldest;
    if(!c){s->overflow++;return 0;}
    /* Duplicate consumption of one queued model must not darken twice. */
    if(c->identity==identity&&c->frame==s->frame)return c->valid;
    if(c->identity!=identity||c->source!=source)c->reported=0;
    c->identity=identity;c->frame=s->frame;
    memcpy(c->origin,origin,sizeof c->origin);
    if(!c->valid||c->source!=source||c->scale!=scale||memcmp(c->basis,basis,sizeof c->basis)){
        c->valid=0;c->source=source;c->scale=scale;memcpy(c->basis,basis,sizeof c->basis);
        double vertices[SOURCE_VERTICES][3];c->floor=INFINITY;
        for(unsigned i=0;i<source->nv;i++){
            double y=0;
            for(unsigned j=0;j<3;j++){
                vertices[i][j]=source->vertices[i][j]*scale/256.;
                y+=vertices[i][j]*basis[j*3+1]/16384.;
            }
            c->floor=fmin(c->floor,y);
        }
        const int32_t zero[3]={0};
        if(!reference_silhouette_build(&s->scratch,vertices,source->nv,
            source->triangles,source->nt,zero,basis)){s->failed++;return 0;}
        size_t bytes=s->scratch.count*sizeof *c->pieces;
        if(bytes){
            GPShadowTrapezoid *pieces=realloc(c->pieces,bytes);
            if(!pieces){s->failed++;return 0;}
            c->pieces=pieces;memcpy(c->pieces,s->scratch.pieces,bytes);
        }
        c->count=s->scratch.count;c->valid=1;
    }
    return c->valid;
}
void reference_vehicle_shadows_surface(reference_vehicle_shadows *s,const gp_render_vertex *v,size_t n,
    const uint32_t *indices,size_t count){
    if(s&&s->camera_ready)reference_surfaces_add(s->surfaces,v,n,indices,count);
}
int reference_vehicle_shadows_submit(reference_vehicle_shadows *s,unsigned opacity,int trace){
    if(!s||!s->camera_ready)return 1;
    unsigned active=0;
    for(unsigned i=0;i<CASTERS;i++){
        Caster *c=&s->casters[i];
        if(c->frame!=s->frame||!c->valid)continue;
        active++;s->scratch.count=c->count;
        for(size_t j=0;j<c->count;j++)for(unsigned k=0;k<4;k++){
            s->scratch.pieces[j].p[k][0]=c->pieces[j].p[k][0]+c->origin[0];
            s->scratch.pieces[j].p[k][1]=c->pieces[j].p[k][1]+c->origin[2];
        }
        /* Contact vehicles can have wheels below the road. All vehicle hulls
         * are excluded as receivers; allow the road up to the model pivot. */
        double ceiling=c->origin[1]+fmax(0,c->floor)+32;
        if(!reference_mesh_receive_shape(s->mesh,s->surfaces,&s->scratch,ceiling,opacity)||
           !gp_native_shadow_project_mesh(s->geometry,s->mesh,&s->camera)){s->failed++;continue;}
        if(!gp_native_shadow_index_count(s->geometry))continue;
        if(!gp_native_shadow_submit(s->geometry))return 0;
        s->submitted++;
        if(trace&&!c->reported){
            fprintf(stderr,"[vehicle-shadow-source] model=%08x name=%s xyz=%d,%d,%d scale=%u pieces=%zu triangles=%zu\n",
                c->identity,c->source->name,c->origin[0],c->origin[1],c->origin[2],c->scale,c->count,
                gp_native_shadow_mesh_count(s->mesh));c->reported=1;
        }
    }
    if(trace&&(s->frame<4||s->frame%120==0))fprintf(stderr,
        "[vehicle-shadows] frame=%llu active=%u submitted=%u receivers=%zu failed=%u overflow=%u\n",
        (unsigned long long)s->frame,active,s->submitted,reference_surfaces_count(s->surfaces),s->failed,s->overflow);
    return 1;
}
