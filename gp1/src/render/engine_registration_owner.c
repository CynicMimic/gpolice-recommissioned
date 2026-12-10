#include "engine_registration_owner.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { REG_BASE=0x5429e0u, MAP_BASE=0x5669e0u };
typedef struct { uint64_t revision;uint32_t handle,address;int committed; } owner_entry;
typedef struct { uint64_t revision;uint32_t handle,token;int committed; } image_entry;
struct gp_engine_registration_owner {
    gp_engine_textures *cache;
    gp_engine_resources resources;
    gp_engine_registration_mirror mirror;
    void *mirror_context;
    gp_engine_texture_record records[GP_ENGINE_REGISTRATION_CAPACITY];
    gp_engine_texture_record staged[GP_ENGINE_REGISTRATION_CAPACITY];
    gp_engine_texture_slot slots[GP_ENGINE_REGISTRATION_CAPACITY];
    owner_entry entries[GP_ENGINE_REGISTRATION_CAPACITY];
    image_entry images[GP_ENGINE_REGISTRATION_CAPACITY];
    uint32_t last_index,high_water,image_count,next_token;
};
static int fail(char *error,size_t size,const char *message){
    if(error&&size)snprintf(error,size,"%s",message);
    return 0;
}
static uint32_t word(const uint8_t *p){
    return (uint32_t)p[0]|(uint32_t)p[1]<<8|
           (uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
static void put(uint8_t *p,uint32_t x){
    for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(x>>(i*8));
}
static int same_dimensions(const gp_engine_texture_record *r,unsigned w,unsigned h){
    float rw,rh;memcpy(&rw,r->bytes+28,4);memcpy(&rh,r->bytes+32,4);
    return rw==(float)w && rh==(float)h;
}

/* Fixtures that link this file without engine_texture.c have no texture memo
 * to invalidate; the real counter there overrides this (Rewrite 1). */
__attribute__((weak)) void gp_engine_resource_changed(void){}
gp_engine_registration_owner *gp_engine_registration_owner_create(
    gp_engine_textures *cache,const gp_engine_resources *resources,
    gp_engine_registration_mirror mirror,void *mirror_context){
    gp_engine_resource_changed();
    if(!cache||!resources||!resources->acquire||!resources->release||!mirror)return NULL;
    gp_engine_registration_owner *o=calloc(1,sizeof *o);
    if(o){o->cache=cache;o->resources=*resources;o->mirror=mirror;
        o->mirror_context=mirror_context;o->next_token=0x71000000u;}
    return o;
}
void gp_engine_registration_owner_destroy(gp_engine_registration_owner *o){gp_engine_resource_changed();free(o);}

int gp_engine_registration_owner_register(gp_engine_registration_owner *o,
    uint32_t handle,uint32_t force_flag,uint8_t mode_flags,
    char *error,size_t error_size){
    gp_engine_resource_changed();
    if(!o||!handle||handle&3u)return fail(error,error_size,"Invalid untagged owner handle cell");
    gp_engine_blob blob={0};
    if(!o->resources.acquire(o->resources.context,handle,&blob))
        return fail(error,error_size,"TEX owner unavailable");
    int ok=0;
    if(!blob.data||blob.size!=32||!blob.address||!blob.revision||blob.address&3u){
        fail(error,error_size,"Invalid TEX descriptor identity");goto done;
    }
    gp_engine_texture_description description;
    if(!gp_engine_texture_describe(blob.data,blob.size,&description,error,error_size))goto done;
    memcpy(o->staged,o->records,sizeof o->records);
    uint32_t count=o->last_index;
    gp_engine_texture_registration_input input={.owner_handle=handle,
        .mode_flags=mode_flags,.force_flag=force_flag};
    memcpy(input.descriptor,blob.data,8);
    gp_engine_texture_registration_result result;
    if(!gp_engine_texture_registration_apply(&input,o->staged,
        GP_ENGINE_REGISTRATION_CAPACITY,&count,&result)){
        fail(error,error_size,"OEM registration table capacity reached");goto done;
    }
    uint32_t index=result.index;
    if(!same_dimensions(&o->staged[index],description.width,description.height)){
        fail(error,error_size,"Reused OEM registration dimensions changed");goto done;
    }
    if(index<=o->last_index&&o->entries[index].committed&&o->entries[index].handle!=handle){
        fail(error,error_size,"OEM registration owner alias");goto done;
    }
    int changed=0;
    if(!gp_engine_texture_stage(o->cache,handle,0,&changed,error,error_size))goto done;
    gp_engine_texture texture;
    if(!gp_engine_texture_metadata(o->cache,handle,&texture)||
       texture.revision!=blob.revision||texture.width!=description.width||
       texture.height!=description.height){
        fail(error,error_size,"TEX revision changed during native registration");goto done;
    }
    /* Native image identity belongs to the owning handle cell, independently
     * of the OEM record index. A frontend reset can reuse that record while
     * the earlier image remains GPU-resident. PAL/BMP changes force a new
     * token through the staged-image change bit. */
    image_entry *image=NULL;
    for(uint32_t i=0;i<o->image_count;i++)if(o->images[i].handle==handle){image=&o->images[i];break;}
    if(!image && o->image_count>=GP_ENGINE_REGISTRATION_CAPACITY){fail(error,error_size,"Native image identity capacity reached");goto done;}
    int new_token=!image||image->revision!=blob.revision||changed;
    uint32_t token=new_token?o->next_token:image->token;
    if(new_token&&token==UINT32_MAX){fail(error,error_size,"Logical texture tokens exhausted");goto done;}
    gp_engine_texture_record record=o->staged[index];
    record.bytes[4]|=0x30;
    put(record.bytes+0x44,index);
    gp_engine_texture_slot slot={0};
    put(slot.bytes+8,token);put(slot.bytes+12,token);
    gp_engine_registration_mirror_event event={.kind=GP_REGISTRATION_MIRROR_COMMIT,
        .last_index=count,.previous_last_index=o->last_index,
        .registration_index=index,.registration_address=REG_BASE+72u*index,
        .descriptor_address=blob.address,
        .map_address=MAP_BASE+4u*index,.slot_index=index,
        .record=record,.slot=slot};
    if(!o->mirror(o->mirror_context,&event)){
        fail(error,error_size,"Native registration guest mirror failed");goto done;
    }
    o->records[index]=record;o->slots[index]=slot;o->last_index=count;
    if(index>o->high_water)o->high_water=index;
    o->entries[index]=(owner_entry){blob.revision,handle,blob.address,1};
    if(!image)image=&o->images[o->image_count++];
    *image=(image_entry){blob.revision,handle,token,1};
    if(new_token)o->next_token++;
    if(error&&error_size)error[0]=0;
    ok=1;
done:
    o->resources.release(o->resources.context,handle);
    return ok;
}

int gp_engine_registration_owner_resolve(const gp_engine_registration_owner *o,
    uint32_t index,uint32_t handle,gp_engine_texture_slot_link *out){
    if(!o||!out||!index||index>=GP_ENGINE_REGISTRATION_CAPACITY||
       !o->entries[index].committed||o->entries[index].handle!=handle)return 0;
    gp_engine_texture texture;
    if(!gp_engine_texture_metadata(o->cache,handle,&texture)||
       texture.revision!=o->entries[index].revision)return 0;
    if(index<=o->last_index)return gp_engine_texture_slot_resolve(o->records,GP_ENGINE_REGISTRATION_CAPACITY,
        o->last_index,index,handle,o->slots,GP_ENGINE_REGISTRATION_CAPACITY,1,out);
    /* OEM 4A1E10 clears record+0 and the active count, but preserves the
     * slot index/token used by 49EAD8. A still-owned descriptor may refer
     * through its unchanged +4 index until that slot is overwritten. */
    if(index>o->high_water)return 0;
    uint32_t slot_index=word(o->records[index].bytes+0x44);
    if(slot_index>=GP_ENGINE_REGISTRATION_CAPACITY)return 0;
    uint32_t token=word(o->slots[slot_index].bytes+8);
    if(!token)return 0;
    *out=(gp_engine_texture_slot_link){handle,index,slot_index,token};
    return 1;
}
int gp_engine_registration_owner_lookup_token(const gp_engine_registration_owner *o,
    uint32_t token,gp_engine_texture_slot_link *out){
    if(!o||!token||!out)return 0;
    for(uint32_t i=0;i<o->image_count;i++)if(o->images[i].token==token)
        return gp_engine_registration_owner_resolve_image(o,o->images[i].handle,out);
    return 0;
}
int gp_engine_registration_owner_resolve_image(const gp_engine_registration_owner *o,
    uint32_t handle,gp_engine_texture_slot_link *out){
    if(!o||!handle||!out)return 0;
    for(uint32_t i=0;i<o->image_count;i++)if(o->images[i].handle==handle){
        gp_engine_texture texture;
        if(!gp_engine_texture_metadata(o->cache,handle,&texture)||
           texture.revision!=o->images[i].revision||!o->images[i].token)return 0;
        *out=(gp_engine_texture_slot_link){handle,0,0,o->images[i].token};
        return 1;
    }
    return 0;
}
int gp_engine_registration_owner_reset(gp_engine_registration_owner *o){
    gp_engine_resource_changed();
    if(!o)return 0;
    gp_engine_registration_mirror_event event={.kind=GP_REGISTRATION_MIRROR_RESET,
        .previous_last_index=o->last_index};
    if(!o->mirror(o->mirror_context,&event))return 0;
    for(uint32_t i=1;i<=o->last_index;i++)put(o->records[i].bytes,0);
    o->last_index=0;return 1;
}
uint32_t gp_engine_registration_owner_last_index(const gp_engine_registration_owner *o){
    return o?o->last_index:0;
}
uint32_t gp_engine_registration_owner_high_water(const gp_engine_registration_owner *o){
    return o?o->high_water:0;
}
