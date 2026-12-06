/* Reconstruct original image registration/lifetime and image-rectangle draws.
 * CPU bytes are original assets, never a rendered framebuffer or API packet. */
#include "frontend_background.h"
#include "frontend_art.h"
#include "native_session.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define IMAGE_COUNT 100
#define IMAGE_BASE 0x5689e0u
typedef struct {uint32_t texture,owned_pixels;unsigned width,height,art_id;} image_slot;
static image_slot slots[IMAGE_COUNT];static gp_oem_memory memory;static int attached;
static gp_frontend_art *masters;
static int loading_scope;
static unsigned last_background_id;
static int last_background_slot=-1;
uint32_t gp_frontend_settings_backdrop(void){
 return attached && last_background_slot>=0?slots[last_background_slot].texture:0;
}
static void fail(uint32_t entry,const char *message){fprintf(stderr,"[native-frontend] engine0x%08x: %s\n",entry,message);abort();}
static uint32_t word(uint32_t address){uint8_t b[4];if(address>UINT32_MAX-4||!memory.read(memory.context,address,b,4))fail(address,"unmapped image data");return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;}
static void put(uint32_t address,uint32_t x){uint8_t b[4];for(unsigned i=0;i<4;i++)b[i]=(uint8_t)(x>>(i*8));if(!memory.write(memory.context,address,b,4))fail(address,"unmapped image destination");}
static uint32_t record(unsigned index){if(index>=IMAGE_COUNT)fail(index,"image index outside original100 slots");return IMAGE_BASE+index*28;}
static int size_valid(unsigned w,unsigned h){return w&&h&&w<=4096&&h<=4096&&(uint64_t)w*h<=16u*1024u*1024u;}
int gp_frontend_bgr555(const uint8_t *source,size_t bytes,unsigned w,unsigned h,uint8_t **out,char *error,size_t n){
    if(out)*out=NULL;
    if(!source||!out||!size_valid(w,h)||(uint64_t)w*h*2>bytes){if(n)snprintf(error,n,"Invalid original BGR555 image dimensions/span");return 0;}
    size_t pixels=(size_t)w*h;uint8_t *rgba=malloc(pixels*4);if(!rgba){if(n)snprintf(error,n,"Cannot allocate native image pixels");return 0;}
    for(size_t i=0;i<pixels;i++){unsigned c=source[i*2]|(unsigned)source[i*2+1]<<8;
        rgba[i*4]=(uint8_t)((c&31)*255/31);rgba[i*4+1]=(uint8_t)(((c>>5)&31)*255/31);rgba[i*4+2]=(uint8_t)(((c>>10)&31)*255/31);rgba[i*4+3]=255;}
    *out=rgba;if(n)error[0]=0;return 1;
}
static void release_slot(unsigned index,int source){
    if(last_background_slot==(int)index)last_background_slot=-1;
    image_slot *s=&slots[index];if(s->texture&&!gp_render_texture_release(s->texture))fail(index,gp_render_error());s->texture=0;
    if(source&&s->owned_pixels){memory.call(memory.context,0x4be0ea,s->owned_pixels);s->owned_pixels=0;}
    if(source)memset(s,0,sizeof *s);
}
static void clear(void){
    for(unsigned i=0;i<IMAGE_COUNT;i++){release_slot(i,1);for(unsigned j=0;j<7;j++)put(record(i)+j*4,0);}
}
int gp_frontend_images_select(int enabled,const char *pack,char *error,size_t size){
    gp_frontend_art *next=NULL;if(enabled){if(!pack){if(size)snprintf(error,size,"Missing frontend master pack path");return 0;}next=gp_frontend_art_load(pack,error,size);if(!next)return 0;}
    gp_frontend_art_destroy(masters);masters=next;if(size)error[0]=0;return 1;
}
int gp_frontend_images_configure(int enabled,const char *pack,char *error,size_t size){
 if(attached){if(size)snprintf(error,size,"Use the completed-frame frontend style switch during a native session");return 0;}
 return gp_frontend_images_select(enabled,pack,error,size);
}
int gp_frontend_images_attach(const gp_oem_memory *m){
    if(attached||!m||!m->read||!m->write||!m->call)return 0;
    memory=*m;attached=1;memset(slots,0,sizeof slots);return 1;
}
void gp_frontend_images_detach(void){
    if(attached){for(unsigned i=0;i<IMAGE_COUNT;i++)release_slot(i,1);attached=0;memset(&memory,0,sizeof memory);}
    gp_frontend_art_destroy(masters);masters=NULL;loading_scope=0;last_background_id=0;
}
static unsigned allocate_slot(void){for(unsigned i=0;i<IMAGE_COUNT;i++)if(!word(record(i))&&!word(record(i)+4))return i;return IMAGE_COUNT;}
static void upload(unsigned index,const uint8_t *data,size_t bytes,unsigned w,unsigned h){
    char error[256];uint8_t *rgba=NULL;
    if(!gp_frontend_bgr555(data,bytes,w,h,&rgba,error,sizeof error))fail(0x4a6614,error);
    uint32_t texture=gp_render_texture_rgba((int)w,(int)h,rgba,(size_t)w*h*4,0);free(rgba);
    if(!texture)fail(0x4a6614,gp_render_error());
    release_slot(index,0);slots[index].texture=texture;slots[index].width=w;slots[index].height=h;
    slots[index].art_id=w==640&&h==480?gp_frontend_original_id(data,(size_t)w*h*2):0;
    put(record(index)+24,0); /* Original prepared flag, with no legacy surface. */
}
static void prepare(unsigned index){
    uint32_t r=record(index),handle=word(r+4),pixels=word(r);unsigned w=word(r+12),h=word(r+16);
    if(!handle&&!pixels)return;
    if(!size_valid(w,h))fail(0x4a6558,"invalid registered original image dimensions");
    if(handle){gp_engine_resources resources;gp_engine_blob blob;
        if(!gp_native_session_resources(&resources)||!resources.acquire(resources.context,handle,&blob))fail(0x4a6558,"cannot lease original image resource");
        upload(index,blob.data,blob.size,w,h);resources.release(resources.context,handle);
    }else{size_t bytes=(size_t)w*h*2;uint8_t *data=malloc(bytes);
        if(!data||pixels>UINT32_MAX-bytes||!memory.read(memory.context,pixels,data,bytes)){free(data);fail(0x4a6558,"unmapped mutable original image");}
        upload(index,data,bytes,w,h);free(data);
    }
}
static void draw(unsigned index,int sx,int sy,int x,int y,int w,int h){
    if(index>=IMAGE_COUNT){if((int32_t)index<0)return;fail(0x4a6900,"invalid image index");}
    if(w<=0||h<=0)return;
    gp_engine_view view;gp_render_phase phase;if(!gp_native_engine_view(&view)||!gp_native_engine_phase(&phase))fail(0x4a6900,"image draw outside native frame");
    image_slot *s=&slots[index];if(!s->texture)prepare(index);if(!s->texture)return;
    if(phase==GP_RENDER_FRONTEND&&!sx&&!sy&&!x&&!y&&w>=639&&w<=640&&h>=479&&h<=480)
        {last_background_id=s->art_id;last_background_slot=(int)index;}
    if(masters&&phase==GP_RENDER_FRONTEND&&s->art_id&&!sx&&!sy&&!x&&!y&&w>=639&&w<=640&&h>=479&&h<=480){
        int result=gp_frontend_art_draw(masters,s->art_id);if(result<0)fail(0x4a6900,gp_frontend_art_error(masters));if(result)return;
    }
    gp_engine_sprite image={sx,sy,w,h,x,y,w,h,{255,255,255,255}};
    gp_engine_rect viewport={0,0,view.width,view.height};gp_engine_face face;char error[256];
    if(!gp_engine_decode_sprite(&image,&viewport,s->width,s->height,&face,error,sizeof error))fail(0x4a6900,error);
    if(face.index_count&&!gp_render_draw(GP_RENDER_UI,s->texture,face.vertices,face.vertex_count,face.indices,face.index_count))fail(0x4a6900,gp_render_error());
}
int gp_frontend_image_entry(uint32_t entry,uint32_t eax,uint32_t edx,uint32_t ebx,uint32_t ecx,uint32_t stack,uint32_t *result){
    if(!gp_native_session_enabled())return 0;
    if(!attached||!result)fail(entry,"native image owner is not attached");
    *result=eax;
    switch(entry){
    case 0x4a62e0: clear();break;
    case 0x4a6338:case 0x4a64cc:{
        if(!eax||!size_valid(edx,ebx))fail(entry,"invalid original image registration");
        unsigned i=allocate_slot();if(i==IMAGE_COUNT){*result=UINT32_MAX;break;}uint32_t r=record(i);release_slot(i,1);
        if(entry==0x4a64cc){uint32_t pixels=memory.call(memory.context,0x4aa0d7,edx*ebx*2);if(!pixels)fail(entry,"original image allocation failed");put(eax,pixels);slots[i].owned_pixels=pixels;put(r,pixels);put(r+4,0);}
        else{put(r,0);put(r+4,eax);}
        put(r+8,0);put(r+12,edx);put(r+16,ebx);put(r+20,0);put(r+24,entry==0x4a6338?1:2);*result=i;break;}
    case 0x4a63ac:
        if((int32_t)eax<0)break;
        record(eax);release_slot(eax,1);for(unsigned j=0;j<7;j++)put(record(eax)+j*4,0);break;
    case 0x4a6434:for(unsigned i=0;i<IMAGE_COUNT;i++)if(word(record(i)+24)&3)prepare(i);break;
    case 0x4a6558:if((int32_t)eax>=0)prepare(eax);break;
    case 0x4a6614:{
        record(edx);if(!size_valid(ebx,ecx))fail(entry,"invalid image upload dimensions");size_t bytes=(size_t)ebx*ecx*2;uint8_t *data=malloc(bytes);
        if(!data||eax>UINT32_MAX-bytes||!memory.read(memory.context,eax,data,bytes)){free(data);fail(entry,"unmapped original upload pixels");}
        upload(edx,data,bytes,ebx,ecx);free(data);put(record(edx)+12,ebx);put(record(edx)+16,ecx);break;}
    case 0x4a6900:
        if((int32_t)eax<0)break;
        if(stack>UINT32_MAX-20)fail(entry,"invalid image argument stack");
        /* 4A6946 copies the six fixed source rectangles at52577C. The old
         * hardware path caches these as256px textures, then draws their union
         * at0,0 through640,480. Its caller rectangle is deliberately ignored.
         * Native textures hold the original whole image, so the same source
         * rectangle needs one quad and no legacy texture-limit tiling. */
        if((word(stack+16)&1)&&word(0x57969c)&&(word(0x57962c)&2)){
            uint32_t r=record(eax);
            if(word(r+12)!=640||word(r+16)!=480)fail(entry,"full frontend image must be640x480");
            draw(eax,0,0,0,0,640,480);break;
        }
        draw(eax,(int32_t)edx,(int32_t)ebx,(int32_t)ecx,(int32_t)word(stack+4),(int32_t)word(stack+8),(int32_t)word(stack+12));break;
    case 0x4a7168:{
        if(stack>UINT32_MAX-8)fail(entry,"invalid image rectangle stack");
        int64_t w=(int64_t)(int32_t)ecx-(int32_t)edx,h=(int64_t)(int32_t)word(stack+4)-(int32_t)ebx;
        if(w>INT32_MAX||h>INT32_MAX||w<INT32_MIN||h<INT32_MIN)fail(entry,"original image rectangle overflow");
        draw(eax,(int32_t)edx,(int32_t)ebx,(int32_t)edx,(int32_t)ebx,(int)w,(int)h);break;}
    default:fail(entry,"unknown original image entry");
    }return 1;
}

void gp_frontend_loading_scope(int active){loading_scope=!!active;}
int gp_frontend_loading_active(void){
    unsigned w,h;return loading_scope&&gp_frontend_art_dimensions(masters,2037,&w,&h);
}
int gp_frontend_loading_draw(uint32_t handle){
    return gp_frontend_loading_active()&&(handle==0x51d2c4u||handle==0x51d2d0u||handle==0x51d2dcu||handle==0x51d2e8u);
}
void gp_frontend_loading_frame(void){
    if(!gp_frontend_loading_active())return;
    gp_render_info info;if(!gp_render_get_info(&info))fail(0x458ea4,"loading frame has no viewport");
    const uint32_t handles[]={0x51d2c4u,0x51d2e8u};
    for(unsigned i=0;i<2;i++)
        if(gp_frontend_art_loading_draw(masters,handles[i],info.logical_width,info.logical_height,info.width,info.height)<0)
            fail(0x458ea4,gp_frontend_art_error(masters));
}

/* The root descriptor is retained by Load Mission and Training. The active
 * panel pointer at 506C1C is zero only for the root list; opening those
 * panels sets it to 506BE7. Also require the general-menu image so a stale
 * root descriptor cannot misclassify briefing or loadout. */
int gp_frontend_main_menu_active(void){
    return attached&&last_background_id==1422&&
        word(0x506c18)==0x506be7u&&word(0x506c1c)==0;
}
