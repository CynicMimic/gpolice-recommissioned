#include "engine_registration_owner.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint8_t descriptor[32];
static uint64_t revision=1;
static uint64_t image_revision=1,staged_revision,staged_image_revision;
static uint32_t descriptor_address=0x610000;
static unsigned acquired,released,staged,mirrored,resets;
static int fail_stage,fail_mirror;
static uint32_t cached_handle;
static gp_engine_texture cached;
static uint32_t retained_handle;
static gp_engine_texture retained;
static gp_engine_registration_mirror_event last_event;
static uint32_t le16(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8;}
static void put16(uint8_t *p,uint16_t x){p[0]=(uint8_t)x;p[1]=(uint8_t)(x>>8);}
static uint32_t le32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|
    (uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int acquire(void *context,uint32_t handle,gp_engine_blob *out){
    (void)context;if(!handle)return 0;acquired++;
    *out=(gp_engine_blob){descriptor,sizeof descriptor,descriptor_address,revision};return 1;
}
static void release(void *context,uint32_t handle){(void)context;(void)handle;released++;}
int gp_engine_texture_describe(const uint8_t *data,size_t size,
    gp_engine_texture_description *out,char *error,size_t error_size){
    (void)error;(void)error_size;
    if(!data||size!=32||!le16(data)||!le16(data+2))return 0;
    *out=(gp_engine_texture_description){.width=le16(data),.height=le16(data+2),
        .flags=le16(data+6)};return 1;
}
int gp_engine_texture_stage(gp_engine_textures *cache,uint32_t handle,int nearest,
    int *changed,char *error,size_t size){
    (void)cache;(void)nearest;(void)error;(void)size;staged++;
    if(fail_stage)return 0;
    *changed=handle!=cached_handle||revision!=staged_revision||
        image_revision!=staged_image_revision;
    staged_revision=revision;staged_image_revision=image_revision;
    cached_handle=handle;cached=(gp_engine_texture){.texture=0,
        .width=le16(descriptor),.height=le16(descriptor+2),
        .flags=le16(descriptor+6),.revision=revision};return 1;
}
int gp_engine_texture_metadata(const gp_engine_textures *cache,uint32_t handle,
    gp_engine_texture *out){
    (void)cache;
    if(handle==retained_handle){*out=retained;return 1;}
    if(handle!=cached_handle)return 0;*out=cached;return 1;
}
static int mirror(void *context,const gp_engine_registration_mirror_event *event){
    (void)context;mirrored++;if(fail_mirror)return 0;
    last_event=*event;if(event->kind==GP_REGISTRATION_MIRROR_RESET)resets++;return 1;
}
int main(void){
    put16(descriptor,64);put16(descriptor+2,32);descriptor[6]=0x21;
    gp_engine_resources resources={NULL,acquire,release};
    gp_engine_registration_owner *owner=gp_engine_registration_owner_create(
        (gp_engine_textures*)&resources,&resources,mirror,NULL);
    assert(owner);char error[128];gp_engine_texture_slot_link link;
    fail_stage=1;
    assert(!gp_engine_registration_owner_register(owner,0x600000,1,0x20,error,sizeof error));
    assert(gp_engine_registration_owner_last_index(owner)==0 && mirrored==0);
    fail_stage=0;
    assert(gp_engine_registration_owner_register(owner,0x600000,1,0x20,error,sizeof error));
    assert(gp_engine_registration_owner_last_index(owner)==1 && last_event.last_index==1);
    assert(last_event.kind==GP_REGISTRATION_MIRROR_COMMIT &&
        last_event.registration_address==0x542a28 && last_event.map_address==0x5669e4 &&
        last_event.descriptor_address==0x610000);
    assert(le32(last_event.record.bytes)==0x600000 &&
        (last_event.record.bytes[4]&0x31)==0x31 &&
        le32(last_event.record.bytes+0x44)==1);
    assert(le32(last_event.slot.bytes+8)==0x71000000 &&
        le32(last_event.slot.bytes+8)!=cached.texture);
    assert(gp_engine_registration_owner_resolve(owner,1,0x600000,&link) &&
        link.device_token==0x71000000 && link.owner_handle==0x600000);
    assert(!gp_engine_registration_owner_resolve(owner,1,0x600004,&link));
    descriptor[7]=0x0e;
    assert(gp_engine_registration_owner_register(owner,0x600000,0,0,error,sizeof error));
    assert(gp_engine_registration_owner_last_index(owner)==1 &&
        le32(last_event.slot.bytes+8)==0x71000000 &&
        last_event.record.bytes[5]==0x70);
    descriptor_address=0x610004;
    assert(gp_engine_registration_owner_register(owner,0x600000,0,0,error,sizeof error));
    assert(gp_engine_registration_owner_last_index(owner)==1&&
        le32(last_event.slot.bytes+8)==0x71000000&&
        last_event.descriptor_address==0x610004);
    assert(gp_engine_registration_owner_lookup_token(owner,0x71000000,&link)&&
        link.owner_handle==0x600000&&link.registration_index==0);
    image_revision=2;
    assert(gp_engine_registration_owner_register(owner,0x600000,0,0,error,sizeof error));
    assert(le32(last_event.slot.bytes+8)==0x71000001);
    assert(!gp_engine_registration_owner_lookup_token(owner,0x71000000,&link));
    revision=2;
    assert(gp_engine_registration_owner_register(owner,0x600000,0,0,error,sizeof error));
    assert(le32(last_event.slot.bytes+8)==0x71000002);
    put16(descriptor,128);
    unsigned before_stage=staged,before_mirror=mirrored;
    assert(!gp_engine_registration_owner_register(owner,0x600000,0,0,error,sizeof error));
    assert(staged==before_stage && mirrored==before_mirror);
    put16(descriptor,64);revision=3;fail_mirror=1;
    assert(!gp_engine_registration_owner_register(owner,0x600000,0,0,error,sizeof error));
    assert(gp_engine_registration_owner_last_index(owner)==1 &&
        !gp_engine_registration_owner_resolve(owner,1,0x600000,&link));
    fail_mirror=0;
    assert(gp_engine_registration_owner_register(owner,0x600000,0,0,error,sizeof error));
    assert(le32(last_event.slot.bytes+8)==0x71000003);
    revision=4;descriptor_address=0x610020;
    assert(gp_engine_registration_owner_register(owner,0x600004,0,0,error,sizeof error));
    assert(last_event.registration_index==2 && last_event.slot_index==2 &&
        le32(last_event.slot.bytes+8)==0x71000004);
    assert(gp_engine_registration_owner_reset(owner));
    assert(resets==1 && last_event.previous_last_index==2 &&
        gp_engine_registration_owner_last_index(owner)==0 &&
        gp_engine_registration_owner_high_water(owner)==2 &&
        gp_engine_registration_owner_resolve(owner,2,0x600004,&link) &&
        link.device_token==0x71000004);
    assert(gp_engine_registration_owner_lookup_token(owner,0x71000004,&link));
    assert(gp_engine_registration_owner_register(owner,0x600004,0,0,error,sizeof error));
    assert(last_event.registration_index==1 && le32(last_event.slot.bytes+8)==0x71000004);
    assert(gp_engine_registration_owner_resolve(owner,2,0x600004,&link) &&
        link.device_token==0x71000004);
    retained_handle=0x600004;retained=cached;
    /* A fresh OEM registration can occupy a retained table slot after soft
     * reset. The earlier native image still owns its handle-based token. */
    assert(gp_engine_registration_owner_register(owner,0x600008,0,0,error,sizeof error));
    assert(last_event.registration_index==2 && le32(last_event.slot.bytes+8)==0x71000005);
    assert(gp_engine_registration_owner_lookup_token(owner,0x71000004,&link) &&
        link.owner_handle==0x600004 && link.registration_index==0 &&
        gp_engine_registration_owner_resolve_image(owner,0x600004,&link) &&
        link.device_token==0x71000004 &&
        !gp_engine_registration_owner_resolve(owner,2,0x600004,&link) &&
        gp_engine_registration_owner_resolve(owner,2,0x600008,&link) &&
        link.device_token==0x71000005);
    assert(acquired==released);
    gp_engine_registration_owner_destroy(owner);
    /* OEM record and map arrays each hold 2048 entries, with zero reserved.
     * Cross the former 1024-record limit and reject the first overlapping
     * index without publishing a guest mirror event. */
    owner=gp_engine_registration_owner_create((gp_engine_textures*)&resources,
        &resources,mirror,NULL);assert(owner);
    for(uint32_t i=1;i<GP_ENGINE_REGISTRATION_CAPACITY;i++){
        assert(gp_engine_registration_owner_register(owner,0x700000u+4*i,0,0,error,sizeof error));
        assert(gp_engine_registration_owner_last_index(owner)==i);
        if(i==1025 || i==GP_ENGINE_REGISTRATION_CAPACITY-1)
            assert(last_event.registration_index==i &&
                last_event.registration_address==0x5429e0u+72*i &&
                last_event.map_address==0x5669e0u+4*i);
    }
    before_mirror=mirrored;before_stage=staged;
    assert(!gp_engine_registration_owner_register(owner,0x700000u+4*GP_ENGINE_REGISTRATION_CAPACITY,0,0,error,sizeof error));
    assert(strstr(error,"capacity") && mirrored==before_mirror && staged==before_stage &&
        gp_engine_registration_owner_last_index(owner)==GP_ENGINE_REGISTRATION_CAPACITY-1);
    assert(acquired==released);
    gp_engine_registration_owner_destroy(owner);
    puts("Native registration owner deferred upload, reuse, replacement, reset, and 2047-index boundary passed");
    return 0;
}
