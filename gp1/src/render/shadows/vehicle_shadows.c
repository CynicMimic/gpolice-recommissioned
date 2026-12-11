#include "vehicle_shadows.h"
#include "shadow_distance.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* POSES was 128 until 9 December 2026. High traffic tests about 220 vehicles a
 * frame against the stencil footprint cache, so 128 thrashed and recomputed.
 * A pose's bounds depend only on its key, so the size changes no result. */
enum { CASTERS=256, SOURCE_VERTICES=512, POSES=512, POSE_SLOTS=4096, RECEIVERS=32768 };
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
    gp_shadow_stencil_caster *batch;
    size_t batch_capacity,batch_count,batch_receivers;
    unsigned batches;
    /* Indexes (9 December 2026, traffic density). Nonzero identities are
     * unique among casters: add() reuses an identity's slot and gives a new
     * identity the oldest slot, which held another. identity_slots maps an
     * identity to its caster position plus one (0 = empty), open-addressed,
     * at least twice the capacity. pose_slots is direct-mapped by a hash of
     * the stencil footprint key; a hit is confirmed against the whole key, so
     * a stale or colliding entry only costs a recomputation. Both are NULL
     * with GP_CASTER_INDEX=0, which restores the linear scans. */
    uint32_t *identity_slots;
    unsigned identity_bits;
    uint16_t *pose_slots;
    /* Cockpit shadows: the player's owner and the blocker scratch. */
    uint32_t cockpit_player;
    double (*cockpit_blockers)[3][3];size_t cockpit_blockers_capacity;
};
static int index_enabled(void){
    static int enabled=-1;
    if(enabled<0){const char *v=getenv("GP_CASTER_INDEX");enabled=!(v&&!strcmp(v,"0"));}
    return enabled;
}
static size_t identity_slot(const gp_vehicle_shadows *s,uint32_t identity){
    return (uint32_t)(identity*0x9e3779b1u)>>(32-s->identity_bits);
}
static void identity_insert(gp_vehicle_shadows *s,uint32_t identity,size_t position){
    size_t mask=((size_t)1<<s->identity_bits)-1;
    for(size_t i=identity_slot(s,identity);;i=(i+1)&mask)
        if(!s->identity_slots[i]){s->identity_slots[i]=(uint32_t)position+1;return;}
}
/* Linear-probing deletion by backward shift, so no tombstones accumulate. */
static void identity_remove(gp_vehicle_shadows *s,uint32_t identity){
    size_t mask=((size_t)1<<s->identity_bits)-1,i=identity_slot(s,identity);
    for(;s->identity_slots[i];i=(i+1)&mask)
        if(s->casters[s->identity_slots[i]-1].identity==identity)break;
    if(!s->identity_slots[i])return;
    for(size_t j=(i+1)&mask;s->identity_slots[j];j=(j+1)&mask){
        size_t home=identity_slot(s,s->casters[s->identity_slots[j]-1].identity);
        /* Move j into the hole at i unless its home lies cyclically in (i, j]. */
        if(((j-home)&mask)>=((j-i)&mask)){s->identity_slots[i]=s->identity_slots[j];i=j;}
    }
    s->identity_slots[i]=0;
}
/* Without memory for the index, the linear scans serve every lookup. */
static void identity_rebuild(gp_vehicle_shadows *s){
    free(s->identity_slots);s->identity_slots=NULL;s->identity_bits=0;
    if(!index_enabled())return;
    unsigned bits=9;while(((size_t)1<<bits)<2*(size_t)s->capacity)bits++;
    if(!(s->identity_slots=calloc((size_t)1<<bits,sizeof *s->identity_slots)))return;
    s->identity_bits=bits;
    for(unsigned i=0;i<s->capacity;i++)if(s->casters[i].identity)identity_insert(s,s->casters[i].identity,i);
}
/* The caster holding a nonzero identity, or NULL. */
static Caster *identity_find(const gp_vehicle_shadows *s,uint32_t identity){
    size_t mask=((size_t)1<<s->identity_bits)-1;
    for(size_t i=identity_slot(s,identity);s->identity_slots[i];i=(i+1)&mask)
        if(s->casters[s->identity_slots[i]-1].identity==identity)return &s->casters[s->identity_slots[i]-1];
    return NULL;
}
static int indexed(const gp_vehicle_shadows *s,uint32_t identity){return s->identity_slots&&identity;}
gp_vehicle_shadows *gp_vehicle_shadows_create(void){
    gp_vehicle_shadows *s=calloc(1,sizeof *s);
    if(!s)return NULL;
    s->capacity=CASTERS;s->casters=calloc(s->capacity,sizeof *s->casters);
    if(s->casters)identity_rebuild(s);
    if(index_enabled())s->pose_slots=calloc(POSE_SLOTS,sizeof *s->pose_slots);
    s->surfaces=gp_native_shadow_surfaces_create_scene();
    s->mesh=gp_native_shadow_mesh_create();
    s->geometry=gp_native_shadow_geometry_create();
    if(!s->casters||!s->surfaces||!s->mesh||!s->geometry){gp_vehicle_shadows_destroy(s);return NULL;}
    return s;
}
int gp_vehicle_shadows_stencil(gp_vehicle_shadows *s,gp_shadow_stencil_draw draw){
    if(!s||s->frame)return 0; /* Backend is fixed for this manager lifetime. */
    if(draw&&!s->receivers){s->receivers=malloc(RECEIVERS*sizeof *s->receivers);if(!s->receivers)return 0;}
    if(draw&&!s->batch){s->batch=malloc(64*sizeof *s->batch);if(!s->batch)return 0;s->batch_capacity=64;}
    s->stencil=draw;return 1;
}
void gp_vehicle_shadows_distance(gp_vehicle_shadows *s,uint32_t overall,unsigned percent){
    if(s){s->distance_set=1;s->distance=gp_shadow_distance_limit(overall,percent);s->distance_fade=percent<100;}
}
void gp_vehicle_shadows_player(gp_vehicle_shadows *s,uint32_t identity){
    if(s&&indexed(s,identity)){Caster *c=identity_find(s,identity);if(c)c->player=1;return;}
    if(s)for(unsigned i=0;i<s->capacity;i++)if(s->casters[i].identity==identity)s->casters[i].player=1;
}
void gp_vehicle_shadows_destroy(gp_vehicle_shadows *s){
    if(!s)return;
    if(s->casters)for(unsigned i=0;i<s->capacity;i++)free(s->casters[i].pieces);
    free(s->casters);free(s->receivers);free(s->batch);free(s->identity_slots);free(s->pose_slots);free(s->cockpit_blockers);
    for(unsigned i=0;i<POSES;i++)free(s->poses[i].pieces);
    gp_native_shadow_surfaces_destroy(s->surfaces);
    gp_native_shadow_mesh_destroy(s->mesh);
    gp_native_shadow_geometry_destroy(s->geometry);free(s);
}
void gp_vehicle_shadows_begin(gp_vehicle_shadows *s){
    if(!s)return;
    s->frame++;s->camera_ready=0;s->submitted=s->failed=s->overflow=s->batches=0;
}
void gp_vehicle_shadows_camera(gp_vehicle_shadows *s,const gp_native_shadow_camera *camera){
    if(!s||s->camera_ready||!camera)return;
    s->camera=*camera;s->camera_ready=1;
    gp_native_shadow_surfaces_begin_scene(s->surfaces,camera);
}
static int pose_matches(const Pose *p,const gp_vehicle_source *source,const int16_t basis[9],uint16_t scale){
    return p->used&&p->vertices==source->vertices&&p->nv==source->nv&&p->scale==scale&&
        !memcmp(p->basis,basis,sizeof p->basis);
}
static size_t pose_slot(const gp_vehicle_source *source,const int16_t basis[9],uint16_t scale){
    uint64_t h=(uint64_t)(uintptr_t)source->vertices*0x9e3779b97f4a7c15ull^((uint64_t)source->nv<<16|scale);
    for(unsigned i=0;i<9;i++)h=(h^(uint16_t)basis[i])*0x100000001b3ull;
    return (size_t)(h>>40)&(POSE_SLOTS-1);
}
static Pose *stencil_bounds(gp_vehicle_shadows *s,const gp_vehicle_source *source,
    const int16_t basis[9],uint16_t scale){
    size_t slot=0;
    if(s->pose_slots){
        slot=pose_slot(source,basis,scale);
        Pose *p=&s->poses[s->pose_slots[slot]];
        if(pose_matches(p,source,basis,scale)){p->used=s->frame;return p;}
    }
    Pose *oldest=&s->poses[0];
    for(unsigned i=0;i<POSES;i++){
        Pose *p=&s->poses[i];if(p->used<oldest->used)oldest=p;
        if(pose_matches(p,source,basis,scale)){
            p->used=s->frame;if(s->pose_slots)s->pose_slots[slot]=(uint16_t)i;return p;
        }
    }
    if(s->pose_slots)s->pose_slots[slot]=(uint16_t)(oldest-s->poses);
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
    Caster *c=indexed(s,identity)?identity_find(s,identity):NULL,*oldest=NULL;
    /* Without the identity in the index, this scan finds the same oldest slot
     * the unindexed scan finds when no caster holds the identity. */
    if(!c)for(unsigned i=0;i<s->capacity;i++){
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
        identity_rebuild(s);
    }
    /* Duplicate consumption of one queued model must not darken twice. */
    if(c->identity==identity&&c->frame==s->frame)return c->valid;
    if(c->identity!=identity||c->source!=source)c->reported=0;
    if(s->identity_slots&&c->identity!=identity){
        if(c->identity)identity_remove(s,c->identity);
        identity_insert(s,identity,(size_t)(c-s->casters));
    }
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
    if(s&&indexed(s,model)){Caster *c=identity_find(s,model);if(c)c->owner=owner?owner:model;return;}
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
/* Draw the casters gathered so far in one renderer call and start a new batch.
 * Casters reach the renderer in the same order as one-at-a-time submission. */
static int stencil_flush(gp_vehicle_shadows *s){
    int ok=!s->batch_count||s->stencil(&s->camera,s->batch,s->batch_count,s->receivers,s->batch_receivers);
    if(s->batch_count)s->batches++;
    s->batch_count=s->batch_receivers=0;return ok;
}
/* Select one caster's receivers into the shared batch array. Each caster keeps
 * its own limit of RECEIVERS triangles: when the free space is smaller and the
 * selection does not fit, the batch is drawn first and the selection retried. */
static int stencil_gather(gp_vehicle_shadows *s,const Caster *c,unsigned alpha){
    if(s->batch_count==s->batch_capacity){
        /* Growth failure only shortens the batch; no shadow is dropped. */
        gp_shadow_stencil_caster *p=realloc(s->batch,s->batch_capacity*2*sizeof *p);
        if(p){s->batch=p;s->batch_capacity*=2;}
        else if(!stencil_flush(s))return 0;
    }
    gp_native_shadow_surfaces_exclude(s->surfaces,c->owner);
    double ceiling=caster_ceiling(c);
    double minx=c->bounds[0]+c->origin[0]-1,maxx=c->bounds[1]+c->origin[0]+1;
    double minz=c->bounds[2]+c->origin[2]-1,maxz=c->bounds[3]+c->origin[2]+1;
    size_t count=0;
    int selected=gp_native_shadow_surfaces_stencil(s->surfaces,minx,maxx,minz,maxz,ceiling,
        s->receivers+s->batch_receivers,RECEIVERS-s->batch_receivers,&count);
    if(!selected&&s->batch_receivers){
        if(!stencil_flush(s))return 0;
        selected=gp_native_shadow_surfaces_stencil(s->surfaces,minx,maxx,minz,maxz,ceiling,s->receivers,RECEIVERS,&count);
    }
    if(!selected)return -1;
    if(!count)return 1;
    gp_shadow_stencil_caster *b=&s->batch[s->batch_count++];
    b->source=c->source;memcpy(b->origin,c->origin,sizeof b->origin);memcpy(b->basis,c->basis,sizeof b->basis);
    b->scale=c->scale;b->ceiling=ceiling;memcpy(b->footprint,c->bounds,sizeof b->footprint);
    b->first=s->batch_receivers;b->count=count;b->opacity=alpha;
    s->batch_receivers+=count;s->submitted++;
    return 1;
}
int gp_vehicle_shadows_submit(gp_vehicle_shadows *s,unsigned opacity,int trace){
    if(!s||!s->camera_ready)return 1;
    gp_native_shadow_surfaces_index(s->surfaces);
    unsigned active=0;
    s->batch_count=s->batch_receivers=0;
    for(unsigned i=0;i<s->capacity;i++){
        Caster *c=&s->casters[i];
        if(c->frame!=s->frame||!c->valid)continue;
        unsigned alpha=opacity;
        if(s->distance_set)alpha=(unsigned)lround(opacity*gp_shadow_distance_fade(c->origin,
            s->camera.position,s->distance,s->distance_fade));
        if(!alpha)continue;
        active++;
        if(s->stencil){
            int gathered=stencil_gather(s,c,alpha);
            if(!gathered)return 0;
            if(gathered<0)s->failed++;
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
    if(s->stencil&&!stencil_flush(s))return 0;
    if(trace&&(s->frame<4||s->frame%120==0))fprintf(stderr,
        "[vehicle-shadows] frame=%llu active=%u submitted=%u receivers=%zu failed=%u overflow=%u batches=%u\n",
        (unsigned long long)s->frame,active,s->submitted,gp_native_shadow_surfaces_count(s->surfaces),s->failed,s->overflow,s->batches);
    return 1;
}

int gp_vehicle_shadows_seen(const gp_vehicle_shadows *s,uint32_t model){
    if(s&&indexed(s,model)){const Caster *c=identity_find(s,model);return c&&c->frame==s->frame;}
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

size_t gp_vehicle_shadows_cockpit_casters(gp_vehicle_shadows *s,unsigned opacity,uint32_t player,
    gp_cockpit_caster *out,size_t capacity){
    if(!s||!s->camera_ready)return 0;
    s->cockpit_player=player;
    size_t n=0;
    for(unsigned i=0;i<s->capacity;i++){
        const Caster *c=&s->casters[i];
        if(c->frame!=s->frame||!c->valid||c->player||(player&&c->owner==player))continue;
        /* The same faded opacity as gp_vehicle_shadows_submit. */
        unsigned alpha=opacity;
        if(s->distance_set)alpha=(unsigned)lround(opacity*gp_shadow_distance_fade(c->origin,
            s->camera.position,s->distance,s->distance_fade));
        if(!alpha)continue;
        if(n<capacity){
            gp_cockpit_caster *o=&out[n];
            o->vertices=c->source->vertices;o->triangles=c->source->triangles;
            o->nv=c->source->nv;o->nt=c->source->nt;
            memcpy(o->origin,c->origin,sizeof o->origin);memcpy(o->basis,c->basis,sizeof o->basis);
            o->scale=c->scale;o->ceiling=caster_ceiling(c);o->opacity=alpha;o->owner=c->owner;
        }
        n++;
    }
    return n;
}
int gp_vehicle_shadows_cockpit_near(const gp_vehicle_shadows *s,unsigned opacity,uint32_t player,
    const int32_t eye[3],double reach){
    if(!s||!s->camera_ready||!eye)return 0;
    for(unsigned i=0;i<s->capacity;i++){
        const Caster *c=&s->casters[i];
        if(c->frame!=s->frame||!c->valid||c->player||(player&&c->owner==player))continue;
        if(!(caster_ceiling(c)-eye[1]>-reach))continue;
        /* The footprint as gp_cockpit_shadows_finish finds it: the exact
         * transformed vertex bounds. The GPU backend keeps them per pose. */
        double b[4];
        if(s->stencil)memcpy(b,c->bounds,sizeof b);
        else{
            b[0]=b[2]=INFINITY;b[1]=b[3]=-INFINITY;
            for(unsigned v=0;v<c->source->nv;v++){
                double p[3]={0};
                for(unsigned j=0;j<3;j++)for(unsigned k=0;k<3;k++)
                    p[j]+=c->source->vertices[v][k]*c->scale/256.*c->basis[k*3+j]/16384.;
                b[0]=fmin(b[0],p[0]);b[1]=fmax(b[1],p[0]);b[2]=fmin(b[2],p[2]);b[3]=fmax(b[3],p[2]);
            }
        }
        if(b[1]+c->origin[0]-eye[0]<-reach||b[0]+c->origin[0]-eye[0]>reach||
           b[3]+c->origin[2]-eye[2]<-reach||b[2]+c->origin[2]-eye[2]>reach)continue;
        unsigned alpha=opacity;
        if(s->distance_set)alpha=(unsigned)lround(opacity*gp_shadow_distance_fade(c->origin,
            s->camera.position,s->distance,s->distance_fade));
        if(alpha)return 1;
    }
    return 0;
}
int gp_vehicle_shadows_cockpit_blockers(void *context,double minx,double maxx,double minz,double maxz,
    double floor,double ceiling,uint32_t owner,double (**out)[3][3],size_t *count){
    gp_vehicle_shadows *s=context;*out=NULL;*count=0;
    if(!s||!s->camera_ready)return 0;
    for(;;){
        size_t found=0;
        if(gp_native_shadow_surfaces_blockers(s->surfaces,minx,maxx,minz,maxz,floor,ceiling,owner,s->cockpit_player,
            s->cockpit_blockers,s->cockpit_blockers_capacity,&found)){*out=s->cockpit_blockers;*count=found;return 1;}
        if(found<=s->cockpit_blockers_capacity)return 0; /* collector unusable */
        size_t capacity=s->cockpit_blockers_capacity?s->cockpit_blockers_capacity:256;
        while(capacity<found)capacity*=2;
        double (*p)[3][3]=realloc(s->cockpit_blockers,capacity*sizeof *p);
        if(!p)return 0;
        s->cockpit_blockers=p;s->cockpit_blockers_capacity=capacity;
    }
}
