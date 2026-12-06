#include "vehicle_shadows.h"
#include "shadow_distance.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { CASTERS=256, SOURCE_VERTICES=512, POSES=128 };
typedef struct {
    uint32_t identity,owner;
    uint64_t frame;
    const gp_vehicle_source *source;
    int32_t origin[3];
    int16_t basis[9];
    uint16_t scale;
    GPShadowTrapezoid *pieces;
    size_t count;
    double floor,bounds[4];
    int valid,reported,player;
} Caster;
typedef struct {
    const double (*vertices)[3];
    const uint16_t (*triangles)[3];
    unsigned nv,nt;
    int16_t basis[9];uint16_t scale;
    GPShadowTrapezoid *pieces;
    size_t count;double floor,bounds[4];
    uint64_t used;
} Pose;
struct gp_vehicle_shadows {
    Caster *casters;
    unsigned capacity;
    Pose poses[POSES];
    GPShadowSilhouette scratch;
    gp_native_shadow_surfaces *surfaces;
    gp_native_shadow_mesh *mesh;
    gp_native_shadow_geometry *geometry;
    gp_native_shadow_camera camera;
    uint64_t frame;
    unsigned submitted,failed,overflow;
    int camera_ready,distance_set,distance_fade;
    uint32_t distance;
    gp_shadow_stencil_draw stencil;
    gp_shadow_stencil_receiver *receivers;
};
gp_vehicle_shadows *gp_vehicle_shadows_create(void){
    gp_vehicle_shadows *s=calloc(1,sizeof *s);
    if(!s)return NULL;
    s->capacity=CASTERS;s->casters=calloc(s->capacity,sizeof *s->casters);
    s->surfaces=gp_native_shadow_surfaces_create_scene();
    s->mesh=gp_native_shadow_mesh_create();
    s->geometry=gp_native_shadow_geometry_create();
    if(!s->casters||!s->surfaces||!s->mesh||!s->geometry){gp_vehicle_shadows_destroy(s);return NULL;}
    return s;
}
int gp_vehicle_shadows_stencil(gp_vehicle_shadows *s,gp_shadow_stencil_draw draw){
    if(!s||s->frame)return 0; /* Backend is fixed for this manager lifetime. */
    if(draw&&!s->receivers){s->receivers=malloc(32768*sizeof *s->receivers);if(!s->receivers)return 0;}
    s->stencil=draw;return 1;
}
void gp_vehicle_shadows_distance(gp_vehicle_shadows *s,uint32_t overall,unsigned percent){
    if(s){s->distance_set=1;s->distance=gp_shadow_distance_limit(overall,percent);s->distance_fade=percent<100;}
}
void gp_vehicle_shadows_player(gp_vehicle_shadows *s,uint32_t identity){
    if(s)for(unsigned i=0;i<s->capacity;i++)if(s->casters[i].identity==identity)s->casters[i].player=1;
}
void gp_vehicle_shadows_destroy(gp_vehicle_shadows *s){
    if(!s)return;
    if(s->casters)for(unsigned i=0;i<s->capacity;i++)free(s->casters[i].pieces);
    free(s->casters);free(s->receivers);
    for(unsigned i=0;i<POSES;i++)free(s->poses[i].pieces);
    gp_native_shadow_surfaces_destroy(s->surfaces);
    gp_native_shadow_mesh_destroy(s->mesh);
    gp_native_shadow_geometry_destroy(s->geometry);free(s);
}
void gp_vehicle_shadows_begin(gp_vehicle_shadows *s){
    if(!s)return;
    s->frame++;s->camera_ready=0;s->submitted=s->failed=s->overflow=0;
}
void gp_vehicle_shadows_camera(gp_vehicle_shadows *s,const gp_native_shadow_camera *camera){
    if(!s||s->camera_ready||!camera)return;
    s->camera=*camera;s->camera_ready=1;
    gp_native_shadow_surfaces_begin_scene(s->surfaces,camera);
}
static Pose *stencil_bounds(gp_vehicle_shadows *s,const gp_vehicle_source *source,
    const int16_t basis[9],uint16_t scale){
    Pose *oldest=&s->poses[0];
    for(unsigned i=0;i<POSES;i++){
        Pose *p=&s->poses[i];if(p->used<oldest->used)oldest=p;
        if(p->used&&p->vertices==source->vertices&&p->nv==source->nv&&p->scale==scale&&
           !memcmp(p->basis,basis,sizeof p->basis)){p->used=s->frame;return p;}
    }
    oldest->floor=oldest->bounds[0]=oldest->bounds[2]=INFINITY;
    oldest->bounds[1]=oldest->bounds[3]=-INFINITY;
    for(unsigned i=0;i<source->nv;i++){
        double p[3]={0};
        for(unsigned j=0;j<3;j++)for(unsigned k=0;k<3;k++)
            p[j]+=source->vertices[i][k]*scale/256.*basis[k*3+j]/16384.;
        oldest->floor=fmin(oldest->floor,p[1]);
        oldest->bounds[0]=fmin(oldest->bounds[0],p[0]);oldest->bounds[1]=fmax(oldest->bounds[1],p[0]);
        oldest->bounds[2]=fmin(oldest->bounds[2],p[2]);oldest->bounds[3]=fmax(oldest->bounds[3],p[2]);
    }
    oldest->vertices=source->vertices;oldest->nv=source->nv;oldest->scale=scale;
    memcpy(oldest->basis,basis,sizeof oldest->basis);oldest->used=s->frame;return oldest;
}
int gp_vehicle_shadows_add(gp_vehicle_shadows *s,uint32_t identity,const gp_vehicle_source *source,
    const int32_t origin[3],const int16_t basis[9],uint16_t scale){
    if(!s||!identity||!source||!origin||!basis||!scale||source->nv>SOURCE_VERTICES)return 0;
    if(s->distance_set&&(!s->camera_ready||!gp_shadow_distance_fade(origin,s->camera.position,s->distance,s->distance_fade)))return 0;
    Caster *c=NULL,*oldest=NULL;
    for(unsigned i=0;i<s->capacity;i++){
        Caster *candidate=&s->casters[i];
        if(candidate->identity==identity){c=candidate;break;}
        if(candidate->frame!=s->frame&&(!oldest||candidate->frame<oldest->frame))oldest=candidate;
    }
    if(!c)c=oldest;
    if(!c){
        /* More offscreen casters may reach visible receivers than fit the old
         * visible-only cache. Grow on demand instead of dropping a shadow. */
        unsigned next=s->capacity*2;
        if(next<=s->capacity){s->overflow++;return 0;}
        Caster *p=realloc(s->casters,(size_t)next*sizeof *p);
        if(!p){s->overflow++;return 0;}
        memset(p+s->capacity,0,(next-s->capacity)*sizeof *p);
        c=p+s->capacity;s->casters=p;s->capacity=next;
    }
    /* Duplicate consumption of one queued model must not darken twice. */
    if(c->identity==identity&&c->frame==s->frame)return c->valid;
    if(c->identity!=identity||c->source!=source)c->reported=0;
    c->identity=identity;c->owner=identity;c->frame=s->frame;c->player=0;
    memcpy(c->origin,origin,sizeof c->origin);
    if(!c->valid||c->source!=source||c->scale!=scale||memcmp(c->basis,basis,sizeof c->basis)){
        c->valid=0;c->source=source;c->scale=scale;memcpy(c->basis,basis,sizeof c->basis);
        if(s->stencil){
            const Pose *p=stencil_bounds(s,source,basis,scale);
            c->floor=p->floor;memcpy(c->bounds,p->bounds,sizeof c->bounds);
            c->valid=1;return 1;
        }
        Pose *pose=NULL,*oldest=&s->poses[0];
        for(unsigned i=0;i<POSES;i++){
            Pose *p=&s->poses[i];
            if(p->used<oldest->used)oldest=p;
            if(p->used&&p->vertices==source->vertices&&p->triangles==source->triangles&&
               p->nv==source->nv&&p->nt==source->nt&&p->scale==scale&&
               !memcmp(p->basis,basis,sizeof p->basis)){pose=p;break;}
        }
        if(pose){
            s->scratch.count=pose->count;
            memcpy(s->scratch.pieces,pose->pieces,pose->count*sizeof *pose->pieces);
            c->floor=pose->floor;pose->used=s->frame;
        }else{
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
            if(!gp_shadow_silhouette_build(&s->scratch,vertices,source->nv,
                source->triangles,source->nt,zero,basis)){s->failed++;return 0;}
            if(s->scratch.count){
                GPShadowTrapezoid *pieces=realloc(oldest->pieces,s->scratch.count*sizeof *pieces);
                if(pieces){
                    oldest->pieces=pieces;oldest->count=s->scratch.count;oldest->floor=c->floor;
                    memcpy(pieces,s->scratch.pieces,oldest->count*sizeof *pieces);
                    oldest->vertices=source->vertices;oldest->triangles=source->triangles;
                    oldest->nv=source->nv;oldest->nt=source->nt;oldest->scale=scale;
                    memcpy(oldest->basis,basis,sizeof oldest->basis);oldest->used=s->frame;
                }
            }
        }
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
void gp_vehicle_shadows_surface(gp_vehicle_shadows *s,const gp_render_vertex *v,size_t n,
    const uint32_t *indices,size_t count){
    if(s&&s->camera_ready)gp_native_shadow_surfaces_add(s->surfaces,v,n,indices,count);
}
void gp_vehicle_shadows_surface_pair(gp_vehicle_shadows *s,gp_native_shadow_surfaces *player,
    const gp_render_vertex *v,size_t n,const uint32_t *indices,size_t count){
    gp_native_shadow_surfaces_add_pair(s&&s->camera_ready?s->surfaces:NULL,player,v,n,indices,count);
}
void gp_vehicle_shadows_owner(gp_vehicle_shadows *s,uint32_t model,uint32_t owner){
    if(s)for(unsigned i=0;i<s->capacity;i++)if(s->casters[i].identity==model){
        s->casters[i].owner=owner?owner:model;return;
    }
}
void gp_vehicle_shadows_receiver_owner(gp_vehicle_shadows *s,uint32_t owner){
    if(s)gp_native_shadow_surfaces_owner(s->surfaces,owner);
}
static double caster_ceiling(const Caster *c){
    /* Road vehicles retain the contact allowance around their origin. A debris
     * origin has been shifted by its local pivot and can be outside the piece;
     * only its actual lowest vertex may start a downward shadow. */
    int fragment=c->source->shape_scale&&!c->source->nf;
    return c->origin[1]+((c->player||fragment)?c->floor-2:fmax(0,c->floor)+32);
}
int gp_vehicle_shadows_submit(gp_vehicle_shadows *s,unsigned opacity,int trace){
    if(!s||!s->camera_ready)return 1;
    gp_native_shadow_surfaces_index(s->surfaces);
    unsigned active=0;
    for(unsigned i=0;i<s->capacity;i++){
        Caster *c=&s->casters[i];
        if(c->frame!=s->frame||!c->valid)continue;
        unsigned alpha=opacity;
        if(s->distance_set)alpha=(unsigned)lround(opacity*gp_shadow_distance_fade(c->origin,
            s->camera.position,s->distance,s->distance_fade));
        if(!alpha)continue;
        active++;
        if(s->stencil){
            size_t count=0;
            gp_native_shadow_surfaces_exclude(s->surfaces,c->owner);
            double ceiling=caster_ceiling(c);
            if(!gp_native_shadow_surfaces_stencil(s->surfaces,
                c->bounds[0]+c->origin[0]-1,c->bounds[1]+c->origin[0]+1,
                c->bounds[2]+c->origin[2]-1,c->bounds[3]+c->origin[2]+1,
                ceiling,s->receivers,32768,&count)){s->failed++;continue;}
            if(count){
                if(!s->stencil(&s->camera,c->source,c->origin,c->basis,c->scale,
                    ceiling,c->bounds,s->receivers,count,alpha))return 0;
                s->submitted++;
            }
            continue;
        }
        s->scratch.count=c->count;
        for(size_t j=0;j<c->count;j++)for(unsigned k=0;k<4;k++){
            s->scratch.pieces[j].p[k][0]=c->pieces[j].p[k][0]+c->origin[0];
            s->scratch.pieces[j].p[k][1]=c->pieces[j].p[k][1]+c->origin[2];
        }
        /* Contact vehicles can have wheels below the road. Exclude only this
         * vehicle and its attached parts; other hulls receive and block rays. */
        gp_native_shadow_surfaces_exclude(s->surfaces,c->owner);
        double ceiling=caster_ceiling(c);
        if(!gp_native_shadow_mesh_receive_shape(s->mesh,s->surfaces,&s->scratch,ceiling,alpha)||
           !gp_native_shadow_project_mesh(s->geometry,s->mesh,&s->camera)){
            s->failed++;
            if(trace)fprintf(stderr,"[vehicle-shadow-failure] model=%08x owner=%08x first-hit build/project failed\n",c->identity,c->owner);
            continue;
        }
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
        (unsigned long long)s->frame,active,s->submitted,gp_native_shadow_surfaces_count(s->surfaces),s->failed,s->overflow);
    return 1;
}

int gp_vehicle_shadows_seen(const gp_vehicle_shadows *s,uint32_t model){
    if(s)for(unsigned i=0;i<s->capacity;i++)
        if(s->casters[i].identity==model&&s->casters[i].frame==s->frame)return 1;
    return 0;
}
int gp_vehicle_shadows_add_offscreen(gp_vehicle_shadows *s,uint32_t model,const gp_vehicle_source *source,
    const int32_t origin[3],const int16_t basis[9],uint16_t scale,uint32_t distance){
    if(!s||!s->camera_ready||!source||!origin||!basis||!scale||!distance)return 0;
    double squared=0;
    for(unsigned j=0;j<3;j++){double d=(double)origin[j]-s->camera.position[j];squared+=d*d;}
    if(squared>(double)distance*distance)return 0;
    if(s->stencil){
        const Pose *p=stencil_bounds(s,source,basis,scale);
        if(!gp_native_shadow_surfaces_overlap(s->surfaces,p->bounds[0]+origin[0]-1,p->bounds[1]+origin[0]+1,
            p->bounds[2]+origin[2]-1,p->bounds[3]+origin[2]+1,origin[1]+fmax(0,p->floor)+32))return 0;
        return gp_vehicle_shadows_add(s,model,source,origin,basis,scale);
    }
    /* Conservative exact transformed bounds. No camera-frustum test: a hull
     * above/outside the view can still cast onto a visible receiver below it. */
    double minx=INFINITY,maxx=-INFINITY,minz=INFINITY,maxz=-INFINITY,floor=INFINITY;
    for(unsigned i=0;i<source->nv;i++){
        double p[3]={0};
        for(unsigned j=0;j<3;j++)for(unsigned k=0;k<3;k++)
            p[j]+=source->vertices[i][k]*scale/256.*basis[k*3+j]/16384.;
        minx=fmin(minx,p[0]+origin[0]);maxx=fmax(maxx,p[0]+origin[0]);
        minz=fmin(minz,p[2]+origin[2]);maxz=fmax(maxz,p[2]+origin[2]);floor=fmin(floor,p[1]);
    }
    if(!gp_native_shadow_surfaces_overlap(s->surfaces,minx-1,maxx+1,minz-1,maxz+1,
        origin[1]+fmax(0,floor)+32))return 0;
    return gp_vehicle_shadows_add(s,model,source,origin,basis,scale);
}
