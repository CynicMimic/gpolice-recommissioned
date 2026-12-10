/* Lookup indexes added for traffic density (9 December 2026,
 * docs/TRAFFIC-PERFORMANCE-20261209.md). The indexes must give exactly what
 * the linear scans they replace give:
 *
 *  - the model lifetime registry's index finds the same entry, and the
 *    registry keeps creation order through removals;
 *  - the Medium-tier exclusion rejects a model only when
 *    gp_native_shadow_caster_allowed rejects it for every source;
 *  - a vehicle-shadow manager with the identity and pose indexes ends every
 *    call with the same casters, bounds and results as a second manager whose
 *    indexes are removed, so it scans as before.
 *
 * Run as shadow-indexes and, with GP_CASTER_INDEX=0, as shadow-indexes-linear,
 * where both managers scan and the exclusion is switched off. */
#include "shadows/vehicle_shadows.c"
#include "shadows/native_shadow_casters.c"
/* sources[] is static: include the table, as tests/vehicle_shadows.c does. */
#include "shadows/vehicle_sources.c"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

/* The stencil manager never builds CPU meshes; these complete the link. */
gp_native_shadow_geometry *gp_native_shadow_geometry_create(void){return malloc(1);}
void gp_native_shadow_geometry_destroy(gp_native_shadow_geometry *g){free(g);}
int gp_native_shadow_project_mesh(gp_native_shadow_geometry *g,const gp_native_shadow_mesh *m,
    const gp_native_shadow_camera *c){(void)g;(void)m;(void)c;return 1;}
size_t gp_native_shadow_index_count(const gp_native_shadow_geometry *g){(void)g;return 0;}
int gp_native_shadow_submit(const gp_native_shadow_geometry *g){(void)g;return 1;}

static uint64_t rng=0x9e3779b97f4a7c15ull;
static uint32_t next(void){rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return (uint32_t)(rng>>16);}

/* ---- Registry ---------------------------------------------------------- */
static Entry *linear_entry(uint32_t model){
    uint32_t *saved=slots;slots=NULL;Entry *e=entry_of(model);slots=saved;return e;
}
static void check_registry(const uint32_t *expected,size_t n){
    assert(count==n);
    for(size_t i=0;i<n;i++){
        assert(entries[i].model==expected[i]);
        assert(entry_of(expected[i])==entries+i&&linear_entry(expected[i])==entries+i);
    }
    for(unsigned k=0;k<200;k++){
        uint32_t absent=0x80000000u|next();
        assert(!entry_of(absent)&&!linear_entry(absent));
    }
}
static void registry(void){
    enum{MODELS=3000};
    static uint32_t made[MODELS],expected[MODELS];
    size_t n=0;
    for(size_t i=0;i<MODELS;i++){
        /* Guest heap addresses: aligned, close together, sometimes repeated. */
        made[i]=0x00600000u+0x9cu*(next()%20000u);
        size_t before=count;gp_native_shadow_caster_created(made[i]);
        int fresh=1;for(size_t j=0;j<n;j++)if(expected[j]==made[i])fresh=0;
        if(fresh)expected[n++]=made[i];
        assert(count==before+(size_t)fresh);
    }
    check_registry(expected,n);
    const size_t unique=n;
    assert(!gp_native_shadow_caster_index_enabled()||slots);
    /* Remove half in random order; the rest keep their relative order. */
    for(size_t k=0;k<n/2;k++){
        size_t i=next()%n;uint32_t model=expected[i];
        gp_native_shadow_caster_destroyed(model);
        for(size_t j=i;j+1<n;j++)expected[j]=expected[j+1];
        n--;
        if(k%97==0)check_registry(expected,n);
    }
    check_registry(expected,n);
    gp_native_shadow_caster_destroyed(0x7fffff00u); /* absent: no change */
    check_registry(expected,n);
    /* Removal refills the table in place, without allocating. */
    if(slots){
        uint32_t *table=slots;
        gp_native_shadow_caster_destroyed(expected[0]);
        for(size_t j=0;j+1<n;j++)expected[j]=expected[j+1];
        n--;
        assert(slots==table);check_registry(expected,n);
    }
    /* Without memory for a table (simulated here), lookups and creation use
     * the linear search, and the next removal builds the table again. */
    free(slots);slots=NULL;slot_bits=0;
    for(uint32_t k=0;k<5;k++){
        uint32_t model=0x01000000u+0x9cu*k;
        gp_native_shadow_caster_created(model);expected[n++]=model;
    }
    assert(!slots);check_registry(expected,n);
    gp_native_shadow_caster_destroyed(expected[1]);
    for(size_t j=1;j+1<n;j++)expected[j]=expected[j+1];
    n--;
    assert(!gp_native_shadow_caster_index_enabled()||slots);
    check_registry(expected,n);
    while(n)gp_native_shadow_caster_destroyed(expected[--n]);
    assert(!count&&!entries&&!slots);
    printf("Registry: %d creations, %d unique, removals keep order; index %s\n",
        MODELS,(int)unique,gp_native_shadow_caster_index_enabled()?"on":"off");
}

/* ---- Medium-tier exclusion -------------------------------------------- */
static unsigned char memory[0x10000];
static int read_memory(uint32_t a,void *out,size_t n){
    if(a>sizeof memory||n>sizeof memory-a)return 0;
    memcpy(out,memory+a,n);return 1;
}
static void put(uint32_t a,uint32_t v){memcpy(memory+a,&v,4);}
static void exclusion(void){
    const gp_vehicle_source *whole=gp_vehicle_source_archive(0x1b960d4du);
    assert(whole&&whole->nf&&whole->shape_scale);
    const gp_vehicle_source *fragment=gp_vehicle_source_select(whole,0);
    assert(fragment&&fragment->shape_scale&&!fragment->nf);
    const gp_vehicle_source *candidates[]={whole,fragment,NULL};
    /* Model 0x1000 (vtable 51E22C) belongs to entity 0x4000, whose type varies;
     * model 0x2000 has an unreadable owner. */
    const uint32_t types[]={0x50066c,0x123456,0};
    put(0x1000,0x51e22c);put(0x100c,0x4000);
    put(0x2000,0x51e22c);put(0x200c,0xfffffff0u);
    unsigned rejected=0;
    for(unsigned t=0;t<3;t++){
        put(0x4000,types[t]);
        for(unsigned setting=0;setting<=6;setting++)for(unsigned m=0;m<2;m++){
            uint32_t model=m?0x2000:0x1000;
            int ex=gp_native_shadow_caster_excluded(read_memory,model,setting);
            for(unsigned k=0;k<3;k++)
                if(ex)assert(!gp_native_shadow_caster_allowed(read_memory,model,candidates[k],setting));
            if(setting<3||setting>5)assert(ex);
            if(setting>=4&&setting<=5)assert(!ex);
            if(setting==3&&!m)assert(ex==(types[t]==0x50066c));
            if(setting==3&&m)assert(ex);
            rejected+=(unsigned)ex;
        }
    }
    printf("Exclusion rejects only what every source rejects (%u of 42 cases)\n",rejected);
}

/* ---- Vehicle-shadow caster and pose indexes --------------------------- */
static int stencil_draw(const gp_native_shadow_camera *c,const gp_shadow_stencil_caster *casters,size_t n,
    const gp_shadow_stencil_receiver *r,size_t total){(void)c;(void)casters;(void)n;(void)r;(void)total;return 1;}
static void unindex(gp_vehicle_shadows *s){
    free(s->identity_slots);s->identity_slots=NULL;s->identity_bits=0;
    free(s->pose_slots);s->pose_slots=NULL;
}
static void same(const gp_vehicle_shadows *a,const gp_vehicle_shadows *b){
    assert(a->capacity==b->capacity&&a->frame==b->frame&&a->overflow==b->overflow&&a->failed==b->failed);
    for(unsigned i=0;i<a->capacity;i++){
        const Caster *x=&a->casters[i],*y=&b->casters[i];
        assert(x->identity==y->identity&&x->owner==y->owner&&x->frame==y->frame&&x->source==y->source);
        assert(!memcmp(x->origin,y->origin,sizeof x->origin)&&!memcmp(x->basis,y->basis,sizeof x->basis));
        assert(x->scale==y->scale&&x->valid==y->valid&&x->player==y->player);
        if(x->valid)assert(x->floor==y->floor&&!memcmp(x->bounds,y->bounds,sizeof x->bounds));
    }
    /* Nonzero identities are unique, and the index holds exactly them. */
    size_t held=0;
    for(unsigned i=0;i<a->capacity;i++){
        uint32_t id=a->casters[i].identity;if(!id)continue;held++;
        for(unsigned j=i+1;j<a->capacity;j++)assert(a->casters[j].identity!=id);
        if(a->identity_slots)assert(identity_find(a,id)==&a->casters[i]);
    }
    if(a->identity_slots){
        size_t used=0;for(size_t i=0;i<((size_t)1<<a->identity_bits);i++)used+=!!a->identity_slots[i];
        assert(used==held);
    }
}
static void reference_bounds(const gp_vehicle_source *source,const int16_t basis[9],uint16_t scale,double out[5]){
    out[0]=out[2]=out[4]=INFINITY;out[1]=out[3]=-INFINITY;
    for(unsigned i=0;i<source->nv;i++){
        double p[3]={0};
        for(unsigned j=0;j<3;j++)for(unsigned k=0;k<3;k++)
            p[j]+=source->vertices[i][k]*scale/256.*basis[k*3+j]/16384.;
        out[4]=fmin(out[4],p[1]);
        out[0]=fmin(out[0],p[0]);out[1]=fmax(out[1],p[0]);
        out[2]=fmin(out[2],p[2]);out[3]=fmax(out[3],p[2]);
    }
}
static void casters(void){
    gp_vehicle_shadows *a=gp_vehicle_shadows_create(),*b=gp_vehicle_shadows_create();
    assert(a&&b&&gp_vehicle_shadows_stencil(a,stencil_draw)&&gp_vehicle_shadows_stencil(b,stencil_draw));
    assert(!index_enabled()||(a->identity_slots&&a->pose_slots));
    unindex(b);
    const gp_native_shadow_camera camera={.position={0,10000,0},.matrix={16384,0,0,0,0,-16384,0,16384,0},
        .view={.origin_x=100,.origin_y=100},.focal_x=200,.focal_y=200};
    /* Twelve shapes, 1,500 vehicles, 40 headings: more poses than POSES. */
    const gp_vehicle_source *shapes[12];
    for(unsigned i=0;i<12;i++){shapes[i]=&sources[(i*131)%(sizeof sources/sizeof *sources)];assert(shapes[i]->nv<=SOURCE_VERTICES);}
    int16_t headings[40][9];
    for(unsigned h=0;h<40;h++){
        double t=h*0.157;int16_t c=(int16_t)lround(16384*cos(t)),s=(int16_t)lround(16384*sin(t));
        int16_t m[9]={c,0,(int16_t)-s,0,16384,0,s,0,c};memcpy(headings[h],m,sizeof m);
    }
    unsigned added=0,hits=0,frames=400;
    for(unsigned f=0;f<frames;f++){
        gp_vehicle_shadows_begin(a);gp_vehicle_shadows_begin(b);
        gp_vehicle_shadows_camera(a,&camera);gp_vehicle_shadows_camera(b,&camera);
        /* Busy frames exceed the 256 starting slots, so the table grows. */
        unsigned n=f%50==49?600:next()%300;
        for(unsigned k=0;k<n;k++){
            uint32_t vehicle=next()%1500,id=0x00600000u+0x9cu*vehicle;
            const gp_vehicle_source *src=shapes[vehicle%12];
            const int16_t *basis=headings[(vehicle+(next()%8==0?f:0))%40];
            uint16_t scale=(uint16_t)(256+(vehicle%3)*64);
            int32_t origin[3]={(int32_t)(next()%4000)-2000,1500,(int32_t)(next()%4000)-2000};
            int ra=gp_vehicle_shadows_add(a,id,src,origin,basis,scale);
            int rb=gp_vehicle_shadows_add(b,id,src,origin,basis,scale);
            if(b->identity_slots||b->pose_slots)unindex(b); /* growth rebuilds the index */
            assert(ra==rb);added+=(unsigned)ra;
            switch(next()%4){
            case 0:{uint32_t owner=next()%2?id+4:0;gp_vehicle_shadows_owner(a,id,owner);gp_vehicle_shadows_owner(b,id,owner);break;}
            case 1:{uint32_t probe=next()%3?id:0x00600000u+0x9cu*(next()%1500);
                int sa=gp_vehicle_shadows_seen(a,probe),sb=gp_vehicle_shadows_seen(b,probe);assert(sa==sb);hits+=(unsigned)sa;break;}
            case 2:if(next()%16==0){gp_vehicle_shadows_player(a,id);gp_vehicle_shadows_player(b,id);}break;
            default:{
                /* The pose cache returns correct bounds, hit or miss. */
                double ref[5];reference_bounds(src,basis,scale,ref);
                const Pose *p=stencil_bounds(a,src,basis,scale),*q=stencil_bounds(b,src,basis,scale);
                assert(p->floor==ref[4]&&q->floor==ref[4]);
                for(unsigned j=0;j<4;j++)assert(p->bounds[j]==ref[j]&&q->bounds[j]==ref[j]);
            }}
        }
        /* Identity zero and an identity never added behave as the scans did. */
        assert(gp_vehicle_shadows_seen(a,0)==gp_vehicle_shadows_seen(b,0));
        assert(gp_vehicle_shadows_seen(a,0x7f000000u)==gp_vehicle_shadows_seen(b,0x7f000000u));
        same(a,b);
    }
    printf("Casters: %u frames, %u accepted adds, %u seen hits, capacity %u; indexes %s; identical to the scans\n",
        frames,added,hits,a->capacity,a->identity_slots?"on":"off");
    gp_vehicle_shadows_destroy(a);gp_vehicle_shadows_destroy(b);
}

int main(void){
    registry();
    exclusion();
    casters();
    return 0;
}
