#include "shadows/native_shadow_casters.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned char memory[65536];
static unsigned refreshes,emits;
static int32_t position=100;
static int seen;
static const gp_vehicle_source *last_source;
static int32_t last_origin[3];
static int read_memory(uint32_t a,void *out,size_t n){
    if(a>sizeof memory||n>sizeof memory-a)return 0;
    memcpy(out,memory+a,n);return 1;
}
static void put(uint32_t a,uint32_t v){assert(a+4<sizeof memory);memcpy(memory+a,&v,4);}
static void refresh(uint32_t model,uint32_t tick){
    assert(model==0x1000&&tick==123);refreshes++;
    int16_t basis[]={16384,0,0,0,16384,0,0,0,16384};
    int32_t origin[]={position,20000,3000};uint16_t scale=256;
    memcpy(memory+model+0x3e,basis,sizeof basis);
    memcpy(memory+model+0x54,origin,sizeof origin);
    memcpy(memory+model+0x88,&scale,2);
}
static int already_seen(void *ctx,uint32_t model){assert(!ctx&&model==0x1000);return seen;}
static void emit(void *ctx,uint32_t model,const gp_vehicle_source *source,
    const int32_t origin[3],const int16_t basis[9],uint16_t scale){
    assert(!ctx&&model==0x1000&&source&&
        basis[0]==16384&&scale==256);emits++;last_source=source;
    memcpy(last_origin,origin,sizeof last_origin);
}
int main(void){
    const gp_native_shadow_caster_io io={read_memory,refresh,already_seen,emit,NULL};
    put(0x1000,0x51e22c);put(0x1028,0x2000);put(0x1034,0x3000);
    put(0x1096,UINT32_MAX);
    put(0x100c,0x4000);put(0x2000,0x1649a289);
    assert(gp_native_shadow_caster_owner(read_memory,0x1000)==0x4000);
    put(0x4000,0x51e22c);put(0x400c,0x5000);
    assert(gp_native_shadow_caster_owner(read_memory,0x1000)==0x5000);
    put(0x500c,0x7000); /* Entity's world owner must not merge unrelated vehicles. */
    assert(gp_native_shadow_caster_owner(read_memory,0x1000)==0x5000);
    put(0x400c,0x1000);assert(!gp_native_shadow_caster_owner(read_memory,0x1000));
    put(0x4000,0);put(0x400c,0);put(0x500c,0);
    assert(!gp_native_shadow_caster_owner(read_memory,0xfffffff8));
    gp_native_shadow_caster_created(0x1000);gp_native_shadow_caster_created(0x1000);
    assert(gp_native_shadow_casters_count()==1);
    /* Never drawn and never loaded: identify the original archive tag without
     * invoking the resource loader. Membership survives invisible frames. */
    assert(gp_native_shadow_casters_collect(&io,0x5000,123)==1);
    assert(emits==1&&refreshes==1&&last_source->location==0x1649a289);
    position=999;
    assert(gp_native_shadow_casters_collect(&io,0x5000,123)==1);
    assert(emits==2&&refreshes==2);
    /* A visible instance uses its already captured exact pose once. */
    seen=1;assert(!gp_native_shadow_casters_collect(&io,0x5000,123));assert(refreshes==2);seen=0;
    /* Resident and unloaded forms resolve the same original model. */
    put(0x2000,0x6000);put(0x6000-16,0x2000);put(0x6000-12,0x1649a289);
    put(0x6000-24,(uint32_t)last_source->bytes+6);put(0x6000-20,6);
    assert(gp_native_shadow_casters_collect(&io,0x5000,123)==1);
    put(0x6000-24,20);assert(!gp_native_shadow_casters_collect(&io,0x5000,123));
    put(0x2000,0x1649a289);
    put(0x400c,0x5000);assert(!gp_native_shadow_casters_collect(&io,0x5000,123));
    put(0x400c,0x4000);assert(!gp_native_shadow_casters_collect(&io,0x5000,123));
    put(0x400c,0);
    gp_native_shadow_caster_destroyed(0x1000);assert(!gp_native_shadow_casters_count());
    assert(!gp_native_shadow_casters_collect(&io,0x5000,123));
    /* Address reuse must not reuse the prior model's source or lifetime. */
    put(0x2000,0x161374c9);gp_native_shadow_caster_created(0x1000);
    assert(gp_native_shadow_casters_collect(&io,0x5000,123)==1);
    assert(last_source->location==0x161374c9);
    const gp_vehicle_source *hull=last_source;
    /* Debris reuses the same resource and model type, selecting one polygon.
     * Selection is live state, not part of the cached archive identity. */
    for(unsigned face=0;face<hull->nf;face++){
        put(0x1096,face);
        assert(gp_native_shadow_casters_collect(&io,0x5000,123)==1);
        assert(last_source==hull->faces+face&&last_source->nv<=16&&
            last_source->nt==last_source->nv-2&&last_origin[0]==position);
    }
    put(0x1096,hull->nf);assert(!gp_native_shadow_casters_collect(&io,0x5000,123));
    put(0x1096,0xfffffffe);assert(!gp_native_shadow_casters_collect(&io,0x5000,123));
    put(0x1096,UINT32_MAX);
    assert(gp_native_shadow_casters_collect(&io,0x5000,123)==1&&last_source==hull);
    /* Nonzero debris pivot is subtracted BEFORE the bank/scale, matching the
     * original renderer's signed nearest rounding into raw SHP coordinates. */
    const int16_t quarter_turn[9]={0,0,16384,0,16384,0,-16384,0,0};
    gp_vehicle_source fixture=*hull;fixture.shape_scale=512;
    put(0x1060,5);put(0x1064,(uint32_t)-7);put(0x1068,2);
    int32_t pivot_origin[3]={100,200,300};
    assert(gp_native_shadow_caster_shape(read_memory,&fixture,0,0x103e,
        quarter_turn,512,pivot_origin)==hull->faces);
    assert(pivot_origin[0]==104&&pivot_origin[1]==216&&pivot_origin[2]==288);
    int32_t unchanged[3];memcpy(unchanged,pivot_origin,sizeof unchanged);
    assert(!gp_native_shadow_caster_shape(read_memory,&fixture,fixture.nf,0x103e,
        quarter_turn,512,pivot_origin)&&!memcmp(unchanged,pivot_origin,sizeof unchanged));
    assert(!gp_native_shadow_caster_shape(read_memory,&fixture,0,0xfffffff0,
        quarter_turn,512,pivot_origin));
    put(0x1060,INT32_MAX);
    assert(!gp_native_shadow_caster_shape(read_memory,&fixture,0,0x103e,
        quarter_turn,512,pivot_origin)&&!memcmp(unchanged,pivot_origin,sizeof unchanged));
    put(0x1060,0);put(0x1064,0);put(0x1068,0);
    /* Animation eligibility uses current lazy position and selected 3D range,
     * independently of visibility. It never changes the stored visible bit. */
    const int32_t eye[3]={100,20000,3000};
    assert(memory[0x107d]==0);
    put(0x8000,0x51e244);put(0x8018,0x1000);
    assert(gp_native_shadow_caster_needs_animation(&io,0x8000,0x5000,123,eye,899)==0x1000);
    assert(memory[0x807d]==0&&memory[0x107d]==0);
    put(0x8018,0x9000);assert(!gp_native_shadow_caster_needs_animation(&io,0x8000,0x5000,123,eye,899));
    put(0x8018,0xfffffff0);assert(!gp_native_shadow_caster_needs_animation(&io,0x8000,0x5000,123,eye,899));
    put(0x8018,0x1000);put(0x8000,0xdeadbeef);
    assert(!gp_native_shadow_caster_needs_animation(&io,0x8000,0x5000,123,eye,899));
    assert(gp_native_shadow_caster_needs_animation(&io,0x1000,0x5000,123,eye,899));
    assert(!gp_native_shadow_caster_needs_animation(&io,0x1000,0x5000,123,eye,898));
    position=100;assert(gp_native_shadow_caster_needs_animation(&io,0x1000,0x5000,123,eye,1));
    assert(memory[0x107d]==0);
    int32_t extreme[3]={INT32_MIN,INT32_MAX,INT32_MIN};
    assert(!gp_native_shadow_caster_needs_animation(&io,0x1000,0x5000,123,extreme,8388608));
    unsigned before=refreshes;
    assert(!gp_native_shadow_caster_needs_animation(&io,0x1000,0x5000,123,eye,0));
    assert(!gp_native_shadow_caster_needs_animation(&io,0x1000,0x5000,123,eye,8388609));
    assert(!gp_native_shadow_caster_needs_animation(&io,0x9000,0x5000,123,eye,100));
    assert(!gp_native_shadow_caster_needs_animation(&io,0xfffffff0,0x5000,123,eye,100));
    put(0x400c,0x5000);assert(!gp_native_shadow_caster_needs_animation(&io,0x1000,0x5000,123,eye,100));
    put(0x400c,0x4000);assert(!gp_native_shadow_caster_needs_animation(&io,0x1000,0x5000,123,eye,100));
    put(0x400c,0);put(0x2000,0xdeadbeed);
    assert(!gp_native_shadow_caster_needs_animation(&io,0x1000,0x5000,123,eye,100));
    put(0x2000,0x161374c9);assert(refreshes==before);
    gp_native_shadow_caster_destroyed(0x1000);
    assert(!gp_native_shadow_caster_needs_animation(&io,0x1000,0x5000,123,eye,100));
    for(unsigned i=1;i<600;i++)gp_native_shadow_caster_created(i*16);
    assert(gp_native_shadow_casters_count()==599);
    for(unsigned i=1;i<600;i++)gp_native_shadow_caster_destroyed(i*16);
    assert(!gp_native_shadow_casters_count());
    puts("Offscreen caster lifecycle, never-seen/unloaded source, current pose, owner guard, removal and reuse passed");
}
