#include "native_shadow_casters.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
typedef struct {uint32_t model,location;size_t bytes;const gp_vehicle_source *source;} Entry;
static Entry *entries;
static size_t count,capacity;
/* Model -> registry position (9 December 2026, traffic density). High traffic
 * registers about 250 models, and the animation hook looked each one up by a
 * linear search once a frame. Positions are stored plus one (0 = empty) in an
 * open-addressed table at least twice the registry's capacity. Removal shifts
 * later entries down to keep the registry's order, which is the order casters
 * are emitted in, so it refills the table; creation and removal are model
 * lifetime events, far rarer than lookups. GP_CASTER_INDEX=0 restores the
 * linear searches and the late Medium-tier rejection for comparisons. */
static uint32_t *slots;
static unsigned slot_bits;
int gp_native_shadow_caster_index_enabled(void){
    static int enabled=-1;
    if(enabled<0){const char *v=getenv("GP_CASTER_INDEX");enabled=!(v&&!strcmp(v,"0"));}
    return enabled;
}
static size_t slot_of(uint32_t model){return (uint32_t)(model*0x9e3779b1u)>>(32-slot_bits);}
static void index_insert(size_t position){
    size_t mask=((size_t)1<<slot_bits)-1;
    for(size_t i=slot_of(entries[position].model);;i=(i+1)&mask)
        if(!slots[i]){slots[i]=(uint32_t)position+1;return;}
}
/* A table of the right size is cleared and refilled in place, so removal never
 * allocates. Without memory for a new table, entry_of searches linearly. */
static void index_rebuild(void){
    if(!capacity||!gp_native_shadow_caster_index_enabled()){free(slots);slots=NULL;slot_bits=0;return;}
    unsigned bits=9;while(((size_t)1<<bits)<2*capacity)bits++;
    if(slots&&bits==slot_bits)memset(slots,0,((size_t)1<<bits)*sizeof *slots);
    else{
        free(slots);slot_bits=0;
        if(!(slots=calloc((size_t)1<<bits,sizeof *slots)))return;
        slot_bits=bits;
    }
    for(size_t i=0;i<count;i++)index_insert(i);
}
/* The entry for a live model, or NULL. Models are unique in the registry. */
static Entry *entry_of(uint32_t model){
    if(!slots){
        for(size_t i=0;i<count;i++)if(entries[i].model==model)return entries+i;
        return NULL;
    }
    size_t mask=((size_t)1<<slot_bits)-1;
    for(size_t i=slot_of(model);slots[i];i=(i+1)&mask)
        if(entries[slots[i]-1].model==model)return entries+slots[i]-1;
    return NULL;
}
size_t gp_native_shadow_casters_count(void){return count;}
void gp_native_shadow_caster_created(uint32_t model){
    if(!model||entry_of(model))return;
    int grown=count==capacity;
    if(grown){
        size_t next=capacity?capacity*2:256;
        Entry *p=realloc(entries,next*sizeof *p);
        if(!p){fprintf(stderr,"[vehicle-shadow] Cannot retain model lifetime registry\n");abort();}
        entries=p;capacity=next;
    }
    entries[count++]=(Entry){.model=model};
    if(grown)index_rebuild();
    else if(slots)index_insert(count-1);
}
void gp_native_shadow_caster_destroyed(uint32_t model){
    Entry *e=entry_of(model);
    if(e){
        size_t i=(size_t)(e-entries);
        memmove(entries+i,entries+i+1,(count-i-1)*sizeof *entries);count--;
        index_rebuild();
    }
    if(!count){free(entries);entries=NULL;capacity=0;index_rebuild();}
}
static int word(const gp_native_shadow_caster_io *io,uint32_t a,uint32_t *v){
    return a&&a<=UINT32_MAX-4&&io->read(a,v,4);
}
static int player_owned(const gp_native_shadow_caster_io *io,uint32_t model,uint32_t player){
    /* Model children can be owned by their parent model, not directly by the
     * aircraft. Walk the original generic owner chain, with a corruption bound. */
    for(unsigned n=0;n<64&&model;n++){
        if(model==player)return 1;
        if(!word(io,model+0x0c,&model))return 1;
    }
    return model!=0;
}
uint32_t gp_native_shadow_caster_owner(int (*read)(uint32_t,void *,size_t),uint32_t model){
    if(!read)return 0;
    for(unsigned i=0;i<64&&model&&model<UINT32_MAX-16;i++){
        uint32_t owner,type;
        if(!read(model+0x0c,&owner,4))return 0;
        if(!owner)return model;
        if(owner>UINT32_MAX-4||!read(owner,&type,4))return 0;
        if(type!=0x51e22c)return owner;
        model=owner;
    }
    return 0;
}
int gp_native_shadow_caster_allowed(int (*read)(uint32_t,void *,size_t),
    uint32_t model,const gp_vehicle_source *source,unsigned setting){
    if(!source||setting<3||setting>5)return 0;
    if(setting<5&&source->shape_scale&&!source->nf)return 0;
    if(setting>=4)return 1;
    uint32_t owner=gp_native_shadow_caster_owner(read,model),type;
    /* Original CivCar constructor 41337F installs 50066C. Unlike asset
     * names this identifies actual ambient traffic, even with shared shapes. */
    return owner&&read(owner,&type,4)&&type!=0x50066c;
}
int gp_native_shadow_caster_excluded(int (*read)(uint32_t,void *,size_t),uint32_t model,unsigned setting){
    if(setting<3||setting>5)return 1;
    if(setting>=4)return 0;
    /* Setting 3's owner test, which gp_native_shadow_caster_allowed applies
     * after its source tests: it rejects ambient traffic whatever the source. */
    uint32_t owner=gp_native_shadow_caster_owner(read,model),type;
    return !(owner&&read(owner,&type,4)&&type!=0x50066c);
}
static int excluded(const gp_native_shadow_caster_io *io,uint32_t model){
    return io->excluded&&gp_native_shadow_caster_index_enabled()&&io->excluded(model);
}
static int allowed(const gp_native_shadow_caster_io *io,Entry *e){
    if(!io->allowed)return 1;
    uint32_t face;
    if(!word(io,e->model+0x96,&face))return 0;
    const gp_vehicle_source *source=gp_vehicle_source_select(e->source,face);
    return source&&io->allowed(e->model,source);
}
const gp_vehicle_source *gp_native_shadow_caster_shape(int (*read)(uint32_t,void *,size_t),
    const gp_vehicle_source *source,uint32_t face,uint32_t transform,
    const int16_t basis[9],uint16_t scale,int32_t origin[3]){
    const gp_vehicle_source *selected=gp_vehicle_source_select(source,face);
    if(!selected||face==UINT32_MAX)return selected;
    int32_t pivot[3],adjusted[3];double offset[3];
    if(!read||!basis||!origin||!scale||!source->shape_scale||!transform||
       transform>UINT32_MAX-0x2e||!read(transform+0x22,pivot,sizeof pivot))return NULL;
    /* Original fragment renderer 48E6C4 selects SHP face[record+24]. It rounds
     * transform+22's pivot into unscaled SHP units (48EA81..48EB30), then
     * subtracts it before rotating the polygon (48EC85..48ECA2). Moving the
     * equivalent rotated offset into origin keeps static fragment GPU buffers
     * reusable and gives culling/floor bounds exactly the selected vertices. */
    for(unsigned k=0;k<3;k++){
        int64_t raw=((int64_t)pivot[k]*256+
            (pivot[k]>0?source->shape_scale/2:-(int64_t)(source->shape_scale/2)))/source->shape_scale;
        if(raw<INT16_MIN||raw>INT16_MAX)return NULL;
        offset[k]=(double)raw*source->shape_scale/256.*scale/256.;
    }
    for(unsigned j=0;j<3;j++){
        double p=origin[j];
        for(unsigned k=0;k<3;k++)p-=offset[k]*basis[k*3+j]/16384.;
        if(p<INT32_MIN+.5||p>INT32_MAX-.5)return NULL;
        adjusted[j]=(int32_t)(p+(p<0?-.5:.5));
    }
    memcpy(origin,adjusted,sizeof adjusted);return selected;
}
static int source_ready(const gp_native_shadow_caster_io *io,Entry *e){
    uint32_t type,slot,cell,location,bytes=0,padding,root;
    if(e->model>UINT32_MAX-0x9c||!word(io,e->model,&type)||type!=0x51e22c||
       !word(io,e->model+0x28,&slot)||!word(io,slot,&cell)||!cell)return 0;
    if((cell&3)==1)location=cell; /* Archive identity; no resource loading. */
    else if(!(cell&3)&&cell>=40){
        uint32_t owner;
        if(!word(io,cell-16,&owner)||owner!=slot||!word(io,cell-12,&location)||
           !word(io,cell-24,&bytes)||!word(io,cell-20,&padding)||padding>=bytes)return 0;
        bytes-=padding;
    }else return 0;
    if(e->location!=location||e->bytes!=bytes){
        e->location=location;e->bytes=bytes;
        e->source=bytes?gp_vehicle_source_find(location,bytes):gp_vehicle_source_archive(location);
    }
    return e->source&&word(io,e->model+0x34,&root)&&root;
}
uint32_t gp_native_shadow_caster_needs_animation(const gp_native_shadow_caster_io *io,
    uint32_t model,uint32_t player,uint32_t tick,const int32_t camera[3],uint32_t distance){
    if(!io||!io->read||!io->refresh||!camera||!distance||distance>8388608||
       model>UINT32_MAX-0x9c)return 0;
    /* 401612/4018E3 normally bind animation flags to the spatial component,
     * not the SHP model. Original 47A63C installs 51E244 and stores its model
     * at +18. Resolve that checked link before consulting model lifetimes. */
    uint32_t type;
    if(!word(io,model,&type))return 0;
    if(type==0x51e244){
        if(!word(io,model+0x18,&model)||!model||model>UINT32_MAX-0x9c)return 0;
    }else if(type!=0x51e22c)return 0;
    Entry *e=entry_of(model);
    if(!e||excluded(io,model)||player_owned(io,model,player)||!source_ready(io,e)||!allowed(io,e))return 0;
    /* The position is also lazily evaluated. Use the original current-tick
     * transform refresh before distance testing; a last-drawn origin can be
     * wrong for a never-seen or moving offscreen vehicle. No animation runs here. */
    io->refresh(model,tick);
    int32_t origin[3];if(!io->read(model+0x54,origin,sizeof origin))return 0;
    uint64_t squared=0,limit=(uint64_t)distance*distance;
    for(unsigned i=0;i<3;i++){
        int64_t delta=(int64_t)origin[i]-camera[i];
        if(delta>(int64_t)distance||delta<-(int64_t)distance)return 0;
        squared+=(uint64_t)(delta*delta);
    }
    return squared<=limit?model:0;
}
size_t gp_native_shadow_casters_collect(const gp_native_shadow_caster_io *io,uint32_t player,uint32_t tick){
    if(!io||!io->read||!io->refresh||!io->seen||!io->emit)return 0;
    size_t emitted=0;
    for(size_t i=0;i<count;i++){
        Entry *e=entries+i;
        /* Every test before the refresh only reads, so their order does not
         * change which models are refreshed or emitted, nor the emit order. */
        if(io->seen(io->context,e->model)||excluded(io,e->model)||player_owned(io,e->model,player)||
           !source_ready(io,e)||!allowed(io,e))continue;
        /* Same source transform refresh used by 47A48C, independent of its
         * subsequent queue/frustum rejection. Destruction removes the entry. */
        io->refresh(e->model,tick);
        int32_t origin[3];int16_t basis[9];uint16_t scale;uint32_t face;
        if(!io->read(e->model+0x3e,basis,sizeof basis)||
           !io->read(e->model+0x54,origin,sizeof origin)||
           !io->read(e->model+0x88,&scale,sizeof scale)||!scale||
           !word(io,e->model+0x96,&face))continue;
        const gp_vehicle_source *source=gp_native_shadow_caster_shape(io->read,e->source,
            face,e->model+0x3e,basis,scale,origin);
        if(!source)continue;
        io->emit(io->context,e->model,source,origin,basis,scale);emitted++;
    }
    return emitted;
}
