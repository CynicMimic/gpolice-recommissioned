#include "render/frontend_background.h"
#include "render/native_session.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int gp_render_get_info(gp_render_info *out){*out=(gp_render_info){.logical_width=640,.logical_height=480,.width=640,.height=480};return 1;}
static uint8_t memory[0x600000],source[640*480*2];
static int enabled,frame;
static unsigned uploads,draws,releases,acquires,unpins,allocations,frees;
static uint32_t next_allocation=0x100000;
static uint8_t uploaded[32];static gp_render_vertex last[4];
static int read_memory(void *ctx,uint32_t a,void *out,size_t n){assert(!ctx);if(a>sizeof memory||n>sizeof memory-a)return 0;memcpy(out,memory+a,n);return 1;}
static int write_memory(void *ctx,uint32_t a,const void *data,size_t n){assert(!ctx);if(a>sizeof memory||n>sizeof memory-a)return 0;memcpy(memory+a,data,n);return 1;}
static uint32_t word(uint32_t a){uint32_t x;assert(read_memory(NULL,a,&x,4));return x;}
static void put(uint32_t a,uint32_t x){assert(write_memory(NULL,a,&x,4));}
static uint32_t call(void *ctx,uint32_t entry,uint32_t argument){assert(!ctx);
    if(entry==0x4aa0d7){assert(argument==16);uint32_t p=next_allocation;next_allocation+=32;allocations++;return p;}
    assert(entry==0x4be0ea&&argument>=0x100000&&argument<next_allocation);frees++;return 0;
}
static int acquire(void *ctx,uint32_t handle,gp_engine_blob *out){assert(!ctx&&handle==0x8000);*out=(gp_engine_blob){source,sizeof source,0x9000,1};acquires++;return 1;}
static void release(void *ctx,uint32_t handle){assert(!ctx&&handle==0x8000);unpins++;}
int gp_native_session_resources(gp_engine_resources *out){*out=(gp_engine_resources){NULL,acquire,release};return enabled;}
int gp_native_session_enabled(void){return enabled;}
int gp_native_engine_view(gp_engine_view *out){if(!frame)return 0;*out=(gp_engine_view){read_memory,NULL,0,640,480,0,0,0,1,1000};return 1;}
int gp_native_engine_phase(gp_render_phase *out){if(!frame)return 0;*out=GP_RENDER_FRONTEND;return 1;}
uint32_t gp_render_texture_rgba(int w,int h,const uint8_t *pixels,size_t n,int nearest){assert(((w==4&&h==2)||(w==640&&h==480)||(w==1536&&h==1024))&&n==(size_t)w*h*4&&!nearest);memcpy(uploaded,pixels,32);return ++uploads;}
int gp_render_texture_release(uint32_t texture){assert(texture>0&&texture<=uploads);releases++;return 1;}
int gp_render_draw(gp_render_class type,uint32_t texture,const gp_render_vertex *v,size_t count,const uint32_t *indices,size_t n){assert(type==GP_RENDER_UI&&texture&&count==4&&indices&&n==6);memcpy(last,v,sizeof last);draws++;return 1;}
const char *gp_render_error(void){return "Unexpected renderer failure";}
static uint32_t entry(uint32_t pc,uint32_t a,uint32_t d,uint32_t b,uint32_t c){uint32_t result=0;assert(gp_frontend_image_entry(pc,a,d,b,c,0x2000,&result));return result;}
static void exhaustive_colour(void){
    uint8_t *input=malloc(65536*2),*rgba=NULL;assert(input);char error[256];
    for(unsigned i=0;i<65536;i++){input[i*2]=(uint8_t)i;input[i*2+1]=(uint8_t)(i>>8);}
    assert(gp_frontend_bgr555(input,65536*2,256,256,&rgba,error,sizeof error));
    for(unsigned i=0;i<65536;i++){assert(rgba[i*4]==(i&31)*255/31&&rgba[i*4+1]==((i>>5)&31)*255/31&&rgba[i*4+2]==((i>>10)&31)*255/31&&rgba[i*4+3]==255);}
    free(rgba);rgba=NULL;assert(!gp_frontend_bgr555(input,15,4,2,&rgba,error,sizeof error)&&!rgba);
    assert(!gp_frontend_bgr555(input,65536*2,0,2,&rgba,error,sizeof error));free(input);
}
int main(int argc,char **argv){
    assert(argc==2);
    exhaustive_colour();char error[256];uint32_t ignored;
    assert(!gp_frontend_image_entry(0x4a62e0,0,0,0,0,0,&ignored));
    assert(!gp_frontend_images_configure(1,NULL,error,sizeof error));assert(gp_frontend_images_configure(0,NULL,error,sizeof error));
    gp_oem_memory m={NULL,read_memory,write_memory,call};assert(gp_frontend_images_attach(&m));enabled=1;entry(0x4a62e0,0,0,0,0);
    assert(!gp_frontend_images_configure(0,NULL,error,sizeof error));
    assert(gp_frontend_images_select(0,NULL,error,sizeof error));
    source[0]=31;source[1]=0;source[2]=0xe0;source[3]=3;source[4]=0;source[5]=0x7c;
    uint32_t index=entry(0x4a6338,0x8000,4,2,0);assert(index==0&&word(0x5689e4)==0x8000&&word(0x5689e8)==0&&word(0x5689ec)==4&&word(0x5689f0)==2&&word(0x5689f8)==1);
    entry(0x4a6434,0,0,0,0);assert(uploads==1&&acquires==1&&unpins==1&&word(0x5689f8)==0);
    assert(uploaded[0]==255&&uploaded[1]==0&&uploaded[2]==0&&uploaded[3]==255&&uploaded[5]==255&&uploaded[10]==255);
    frame=1;put(0x2004,10);put(0x2008,4);put(0x200c,2);put(0x2010,0);
    entry(0x4a6900,index,0,0,20);assert(draws==1&&uploads==1&&last[0].x==20&&last[0].y==10&&last[2].x==24&&last[2].y==12&&last[2].u==1&&last[2].v==1);
    entry(0x4a6900,index,0,0,(uint32_t)-1);assert(draws==2&&last[0].x==0&&last[0].u==.25f&&last[2].x==3);
    put(0x2004,2);entry(0x4a7168,index,0,0,4);assert(draws==3&&last[2].x==4&&last[2].y==2);
    frame=0;entry(0x4a6558,index,0,0,0);assert(uploads==2&&releases==1&&acquires==unpins);
    uint32_t mutable=entry(0x4a64cc,0x3000,4,2,0);assert(mutable==1&&allocations==1);uint32_t pixels=word(0x3000);memcpy(memory+pixels,source,16);
    entry(0x4a6558,mutable,0,0,0);assert(uploads==3&&word(0x5689e0+28)==pixels&&word(0x5689e8+28)==0);
    entry(0x4a6614,pixels,mutable,4,2);assert(uploads==4&&releases==2);
    entry(0x4a63ac,mutable,0,0,0);assert(frees==1&&releases==3&&!word(0x5689e0+28));
    entry(0x4a63ac,index,0,0,0);assert(releases==4&&!word(0x5689e4));
    frame=1;index=entry(0x4a6338,0x8000,640,480,0);
    put(0x2004,10);put(0x2008,4);put(0x200c,2);put(0x2010,1);
    /* The flag is ignored unless BOTH original hardware conditions hold. */
    for(unsigned mask=0;mask<4;mask++){
        put(0x57969c,mask&1);put(0x57962c,mask&2);
        entry(0x4a6900,index,0,0,20);
        if(mask==3)assert(last[0].x==0&&last[0].y==0&&last[2].x==640&&last[2].y==480&&last[2].u==1&&last[2].v==1);
        else assert(last[0].x==20&&last[0].y==10&&last[2].x==24&&last[2].y==12);
    }
    unsigned prior=draws;entry(0x4a6900,UINT32_MAX,0,0,0);assert(draws==prior);
    entry(0x4a63ac,index,0,0,0);frame=0;
    for(unsigned i=0;i<100;i++)assert(entry(0x4a6338,0x8000,4,2,0)==i);
    assert(entry(0x4a6338,0x8000,4,2,0)==UINT32_MAX);entry(0x4a62e0,0,0,0,0);
    mutable=entry(0x4a64cc,0x3000,4,2,0);assert(mutable==0&&allocations==2);
    gp_frontend_images_detach();enabled=0;assert(frees==2&&uploads==releases&&acquires==unpins);
    gp_frontend_loading_scope(1);assert(!gp_frontend_loading_active());
    assert(gp_frontend_images_configure(1,argv[1],error,sizeof error));
    gp_frontend_loading_scope(0);assert(!gp_frontend_loading_active());
    prior=draws;gp_frontend_loading_frame();assert(draws==prior);
    gp_frontend_loading_scope(1);assert(gp_frontend_loading_active());
    assert(gp_frontend_loading_draw(0x51d2c4)&&gp_frontend_loading_draw(0x51d2e8));
    assert(!gp_frontend_loading_draw(0x514df4));
    gp_frontend_loading_frame();gp_frontend_loading_frame();assert(draws==prior+4);
    gp_frontend_loading_scope(0);gp_frontend_loading_frame();assert(draws==prior+4);
    gp_frontend_images_detach();assert(!gp_frontend_loading_active()&&uploads==releases);
    puts("PASS: loading scope/repeated progress frames/exit, all65536 BGR555 values, canonical leases, native image slots/capacity/upload/draw/crop/full-background/update/remove/clear and owned mutable-source cleanup");
}
