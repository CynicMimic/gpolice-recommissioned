#include "oem_resources.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OWNER_CAPACITY 4096
#define RESOURCE_LIMIT (64u*1024u*1024u)
typedef struct {uint32_t handle,address;size_t size;uint8_t *data;uint64_t revision;unsigned pins,retained;} owned_resource;
struct gp_oem_resources {gp_oem_memory memory;owned_resource entries[OWNER_CAPACITY];uint64_t serial;uint32_t operation_handle;unsigned recycle_cursor;char error[256];};
static uint32_t u32(const uint8_t *b){return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;}
static unsigned u16(const uint8_t *b){return (unsigned)b[0]|(unsigned)b[1]<<8;}
static int fail(gp_oem_resources *o,const char *message){uint32_t cell=0;uint8_t bytes[4];unsigned used=0,pinned=0,retained=0;
    if(o->operation_handle&&o->memory.read(o->memory.context,o->operation_handle,bytes,4))cell=u32(bytes);
    for(unsigned i=0;i<OWNER_CAPACITY;i++){used+=!!o->entries[i].handle;pinned+=!!o->entries[i].pins;retained+=!!o->entries[i].retained;}
    snprintf(o->error,sizeof o->error,"%s; handle=%08x cell=%08x metadata=%u/%u pinned=%u retained=%u",message,o->operation_handle,cell,used,OWNER_CAPACITY,pinned,retained);return 0;}
static int read_word(const gp_oem_memory *m,uint32_t address,uint32_t *out){uint8_t b[4];if(!m->read(m->context,address,b,4))return 0;*out=u32(b);return 1;}
gp_oem_resources *gp_oem_resources_create(const gp_oem_memory *memory){
    if(!memory || !memory->read || !memory->write || !memory->call)return NULL;
    gp_oem_resources *o=calloc(1,sizeof *o);if(o)o->memory=*memory;return o;
}
int gp_oem_resources_destroy(gp_oem_resources *o){
    if(!o)return 1;
    for(unsigned i=0;i<OWNER_CAPACITY;i++)if(o->entries[i].pins)return fail(o,"Cannot destroy native resource owner with outstanding engine leases");
    for(unsigned i=0;i<OWNER_CAPACITY;i++)free(o->entries[i].data);
    free(o);return 1;
}
const char *gp_oem_resource_error(const gp_oem_resources *o){return o?o->error:"Missing OEM resource owner";}
static int acquire(void *context,uint32_t handle,gp_engine_blob *out){
    gp_oem_resources *o=context;gp_oem_memory *m=&o->memory;
    o->operation_handle=handle;
    if(!handle || !out)return fail(o,"Invalid OEM resource handle");
    owned_resource *slot=NULL;
    for(unsigned i=0;i<OWNER_CAPACITY;i++)if(o->entries[i].handle==handle){slot=&o->entries[i];break;}
    if(!slot)for(unsigned i=0;i<OWNER_CAPACITY;i++)if(!o->entries[i].handle){slot=&o->entries[i];break;}
    /* Unleased copies without retained texture identities are expendable. Original resident blocks,
     * registration tokens and GPU images have separate owners. Reclaim only
     * after the new block has been validated and copied successfully below. */
    if(!slot)for(unsigned i=0;i<OWNER_CAPACITY;i++){
        unsigned candidate=(o->recycle_cursor+i)%OWNER_CAPACITY;
        if(!o->entries[candidate].pins&&!o->entries[candidate].retained){slot=&o->entries[candidate];break;}
    }
    if(!slot)return fail(o,"Native resource metadata capacity reached with all slots leased or retained");
    uint32_t pointer;if(!read_word(m,handle,&pointer))return fail(o,"OEM resource handle is outside owned memory");
    uint32_t cell=pointer;
    int loader_pin=0;
    if((pointer&3)==1){
        pointer=m->call(m->context,0x47f8b8,handle);loader_pin=!(pointer&3) && pointer!=0;
    }
    if(!pointer || pointer&3 || pointer<40){
        if(getenv("GP_RESOURCE_TRACE"))fprintf(stderr,"[native-render] OEM acquire failed: handle=%08x cell=%08x result=%08x loader_pin=%d\n",handle,cell,pointer,loader_pin);
        return fail(o,"OEM resource loader did not return a resident block");
    }
    uint8_t header[40];
    if(!m->read(m->context,pointer-40,header,sizeof header)){
        /* A loader returning unmapped memory is a broken ownership contract;
         * calling its release would dereference that same invalid pointer. */
        return fail(o,"Resident OEM resource header is unmapped");
    }
    uint32_t capacity=u32(header+16),padding=u32(header+20),owner=u32(header+24);unsigned refs=u16(header+34);
    if(owner!=handle || capacity<=padding || padding<4 || capacity-padding>RESOURCE_LIMIT || (!loader_pin && refs==65535)){
        if(loader_pin)m->call(m->context,0x47f888,handle);
        return fail(o,"Invalid OEM resource owner, span or pin capacity");
    }
    if(loader_pin && !refs)return fail(o,"OEM loader returned a block without its required pin");
    /* 470D44 stores payload capacity at header+16 and unused padding at+20.
     * 4708DC stores the owning handle at+24. Payload=header+40 and the
     * original pin counter is payload-6; a resident47F8B8 call does not pin. */
    if(!loader_pin){uint8_t pin[2]={(uint8_t)(refs+1),(uint8_t)((refs+1)>>8)};if(!m->write(m->context,pointer-6,pin,2))return fail(o,"Cannot pin resident OEM resource");}
    if(slot->pins && slot->address!=pointer){m->call(m->context,0x47f888,handle);return fail(o,"OEM resource moved during an outstanding lease");}
    size_t size=capacity-padding;uint8_t *copy=malloc(size);
    if(!copy || !m->read(m->context,pointer,copy,size)){free(copy);m->call(m->context,0x47f888,handle);return fail(o,"OEM resource payload allocation/read failed");}
    int changed=slot->handle!=handle || !slot->data || slot->size!=size || memcmp(slot->data,copy,size);
    if(changed && slot->pins){free(copy);m->call(m->context,0x47f888,handle);return fail(o,"OEM resource changed during an outstanding lease");}
    if(changed){
        if(o->serial==UINT64_MAX){free(copy);m->call(m->context,0x47f888,handle);return fail(o,"Native resource revision space exhausted");}
        free(slot->data);slot->data=copy;slot->size=size;slot->revision=++o->serial;
    }else free(copy);
    if(slot->handle!=handle)o->recycle_cursor=(unsigned)(slot-o->entries+1)%OWNER_CAPACITY;
    slot->handle=handle;slot->address=pointer;slot->pins++;
    *out=(gp_engine_blob){slot->data,slot->size,pointer,slot->revision};o->error[0]=0;return 1;
}
static void release(void *context,uint32_t handle){
    gp_oem_resources *o=context;
    for(unsigned i=0;i<OWNER_CAPACITY;i++){owned_resource *r=&o->entries[i];if(r->handle==handle && r->pins){
        uint32_t address;uint8_t refs[2];
        if(!read_word(&o->memory,handle,&address) || address!=r->address || !o->memory.read(o->memory.context,address-6,refs,2) || !u16(refs)){
            fprintf(stderr,"[native-render] Original resource moved/unpinned while leased\n");abort();
        }
        o->memory.call(o->memory.context,0x47f888,handle);r->pins--;return;
    }}
    fprintf(stderr,"[native-render] Unbalanced original resource release\n");abort();
}
static int address_current(void *context,uint32_t handle,uint32_t address){
    gp_oem_resources *o=context;
    uint32_t pointer;
    if(!o||!handle||!address||!read_word(&o->memory,handle,&pointer))return -1;
    for(unsigned i=0;i<OWNER_CAPACITY;i++)if(o->entries[i].handle==handle && o->entries[i].pins)return -1;
    if(pointer!=address)return 0;
    if(pointer<40)return -1;
    uint32_t owner;
    if(!read_word(&o->memory,pointer-16,&owner))return -1;
    return owner==handle?1:0;
}
gp_engine_resources gp_oem_resource_callbacks(gp_oem_resources *o){return (gp_engine_resources){o,acquire,release,address_current};}
int gp_oem_resources_mirror_tex_index(gp_oem_resources *o,
    uint32_t handle,uint32_t address,uint16_t index){
    if(!o||!handle||!address||address>UINT32_MAX-6u||!index)
        return 0;
    owned_resource *slot=NULL;
    for(unsigned i=0;i<OWNER_CAPACITY;i++)if(o->entries[i].handle==handle){
        slot=&o->entries[i];break;
    }
    if(!slot||!slot->pins||slot->address!=address||slot->size!=32||!slot->data)
        return fail(o,"TEX index mirror requires matching pinned descriptor");
    uint8_t bytes[2]={(uint8_t)index,(uint8_t)(index>>8)};
    if(!o->memory.write(o->memory.context,address+4u,bytes,2))
        return fail(o,"Cannot mirror native TEX registration index");
    memcpy(slot->data+4,bytes,2);
    /* Original indices/tokens keep this descriptor revision beyond a lease,
     * including deferred first upload and GPU suspension. PAL/BMP snapshots
     * can be reclaimed, but published TEX identities live until owner reset. */
    slot->retained=1;
    o->error[0]=0;return 1;
}
int gp_oem_scene_read(const gp_oem_memory *m,float near_depth,float far_depth,gp_engine_view *out,char *error,size_t size){
    if(!m || !m->read || !out || !isfinite(near_depth) || !isfinite(far_depth) || near_depth<=0 || far_depth<=near_depth){if(error&&size)snprintf(error,size,"Invalid native scene depth domain");return 0;}
    const uint32_t palette=0x5419cc;uint32_t width,height,x,y,bias;
    if(!read_word(m,0x588afc,&width) || !read_word(m,0x588b00,&height) || !read_word(m,0x5429d0,&x) || !read_word(m,0x5429d4,&y) || !read_word(m,0x53e010,&bias) || width<1 || height<1 || width>16384 || height>16384){if(error&&size)snprintf(error,size,"Invalid or absent OEM scene coordinates");return 0;}
    uint8_t colours[768];if(!m->read(m->context,palette,colours,sizeof colours)){if(error&&size)snprintf(error,size,"Original active scene palette is unmapped");return 0;}
    *out=(gp_engine_view){m->read,m->context,palette,(int)width,(int)height,(int32_t)x,(int32_t)y,(int32_t)bias,near_depth,far_depth};
    if(error&&size)error[0]=0;
    return 1;
}
