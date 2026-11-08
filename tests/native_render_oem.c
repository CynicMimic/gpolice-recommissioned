#include "oem_resources.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t data[0x590000];static unsigned calls,loads,releases;static uint32_t unavailable;
static void w32(uint32_t a,uint32_t v){for(unsigned i=0;i<4;i++)data[a+i]=(uint8_t)(v>>(i*8));}
static uint32_t r32(uint32_t a){return (uint32_t)data[a]|(uint32_t)data[a+1]<<8|(uint32_t)data[a+2]<<16|(uint32_t)data[a+3]<<24;}
static void w16(uint32_t a,unsigned v){data[a]=(uint8_t)v;data[a+1]=(uint8_t)(v>>8);}
static unsigned refs(uint32_t address){return (unsigned)data[address-6]|(unsigned)data[address-5]<<8;}
static int read_bytes(void *context,uint32_t a,void *out,size_t n){(void)context;if(!a || a>sizeof data || n>sizeof data-a || (unavailable && a<=unavailable && unavailable-a<n))return 0;memcpy(out,data+a,n);return 1;}
static int write_bytes(void *context,uint32_t a,const void *bytes,size_t n){uint8_t prior[2];if(n!=2 || !read_bytes(context,a,prior,n))return 0;memcpy(data+a,bytes,n);return 1;}
static uint32_t call_resource(void *context,uint32_t entry,uint32_t handle){
    (void)context;calls++;
    /* This fixture checks the allocator contract in isolation. The real
     * adapter calls hle_call_guest for these original compiled functions. */
    if(entry==0x47f8b8){assert(r32(handle)==0x101);w32(handle,0x1028);w16(0x1028-6,1);loads++;return 0x1028;}
    assert(entry==0x47f888);uint32_t p=r32(handle);assert(refs(p));w16(p-6,refs(p)-1);releases++;return 0;
}
static void block(uint32_t header,uint32_t handle,unsigned count){w32(header+16,36);w32(header+20,4);w32(header+24,handle);w16(header+34,count);w32(handle,header+40);}
int main(void){
    gp_oem_memory memory={NULL,read_bytes,write_bytes,call_resource};gp_oem_resources *owner=gp_oem_resources_create(&memory);assert(owner);
    gp_engine_resources resource=gp_oem_resource_callbacks(owner);gp_engine_blob one,two,preserved={0};block(0x1000,0x100,2);
    for(unsigned i=0;i<32;i++)data[0x1028+i]=(uint8_t)i;
    assert(resource.acquire(resource.context,0x100,&one));assert(refs(0x1028)==3 && one.size==32 && one.address==0x1028 && one.revision && !memcmp(one.data,data+0x1028,32));
    assert(resource.address_current(resource.context,0x100,0x1028)==-1);
    assert(!gp_oem_resources_mirror_tex_index(owner,0x100,0x2028,1));
    assert(gp_oem_resources_mirror_tex_index(owner,0x100,0x1028,7));
    assert(data[0x102c]==7&&data[0x102d]==0&&one.data[4]==7);
    assert(!gp_oem_resources_destroy(owner));assert(resource.acquire(resource.context,0x100,&two));assert(two.revision==one.revision && two.data==one.data && refs(0x1028)==4);
    data[0x1028]++;assert(!resource.acquire(resource.context,0x100,&preserved));assert(refs(0x1028)==4);data[0x1028]--;
    resource.release(resource.context,0x100);resource.release(resource.context,0x100);assert(refs(0x1028)==2);
    assert(resource.address_current(resource.context,0x100,0x1028)==1);
    assert(!gp_oem_resources_mirror_tex_index(owner,0x100,0x1028,8));
    data[0x1028]++;assert(resource.acquire(resource.context,0x100,&two));assert(two.revision>one.revision && two.data[0]==1);resource.release(resource.context,0x100);
    uint64_t revision=two.revision;block(0x2000,0x100,2);memcpy(data+0x2028,data+0x1028,32);
    assert(resource.acquire(resource.context,0x100,&two));assert(two.address==0x2028 && two.revision==revision);resource.release(resource.context,0x100);
    assert(resource.address_current(resource.context,0x100,0x1028)==0);
    assert(resource.address_current(resource.context,0x100,0x2028)==1);
    w32(0x2018,0x104);assert(resource.address_current(resource.context,0x100,0x2028)==0);w32(0x2018,0x100);
    w32(0x2018,0x104);assert(!resource.acquire(resource.context,0x100,&two));assert(refs(0x2028)==2);w32(0x2018,0x100);
    w16(0x2022,65535);assert(!resource.acquire(resource.context,0x100,&two));assert(refs(0x2028)==65535);w16(0x2022,2);
    unavailable=0x2028;assert(!resource.acquire(resource.context,0x100,&two));assert(refs(0x2028)==2);unavailable=0;
    w32(0x100,0x101);assert(resource.acquire(resource.context,0x100,&two));assert(loads==1 && refs(0x1028)==1);resource.release(resource.context,0x100);assert(!refs(0x1028));
    w32(0x100,3);assert(!resource.acquire(resource.context,0x100,&two));assert(gp_oem_resource_error(owner)[0]);
    assert(gp_oem_resources_destroy(owner));assert(calls==releases+loads);
    /* Extreme + frontend can exceed 4096 distinct descriptors/dependencies.
     * Exercise bounded reuse, pin protection, revision invalidation, and a
     * full simultaneous-lease failure without GPU or original allocator mocks. */
    owner=gp_oem_resources_create(&memory);assert(owner);resource=gp_oem_resource_callbacks(owner);
    enum { COUNT=4096, HANDLES=0x10000, BLOCKS=0x20000 };
    uint64_t first_revision=0;
    for(unsigned i=0;i<COUNT;i++){
        uint32_t h=HANDLES+i*4,head=BLOCKS+i*80;block(head,h,0);
        assert(resource.acquire(resource.context,h,&one));
        if(!i)first_revision=one.revision;
        if(i==1)assert(gp_oem_resources_mirror_tex_index(owner,h,head+40,1));
        /* Keep the oldest copy pinned across all following reclamations. */
        if(i)resource.release(resource.context,h);
    }
    for(unsigned i=COUNT;i<COUNT*2+100;i++){
        uint32_t h=HANDLES+i*4,head=BLOCKS+i*80;block(head,h,0);
        assert(resource.acquire(resource.context,h,&two));assert(two.revision>first_revision);
        resource.release(resource.context,h);
    }
    assert(resource.acquire(resource.context,HANDLES,&two));assert(two.revision==first_revision);
    resource.release(resource.context,HANDLES);resource.release(resource.context,HANDLES);
    /* Published TEX identities survive even with no current lease. */
    assert(resource.acquire(resource.context,HANDLES+4,&two));assert(two.revision==first_revision+1);
    resource.release(resource.context,HANDLES+4);
    assert(resource.acquire(resource.context,HANDLES+8,&two));assert(two.revision>first_revision+COUNT);
    resource.release(resource.context,HANDLES+8);assert(gp_oem_resources_destroy(owner));
    owner=gp_oem_resources_create(&memory);assert(owner);resource=gp_oem_resource_callbacks(owner);
    for(unsigned i=0;i<COUNT;i++)assert(resource.acquire(resource.context,HANDLES+i*4,&one));
    assert(!resource.acquire(resource.context,HANDLES+COUNT*4,&two));
    assert(strstr(gp_oem_resource_error(owner),"all slots leased or retained"));
    assert(strstr(gp_oem_resource_error(owner),"metadata=4096/4096 pinned=4096"));
    resource.release(resource.context,HANDLES+4);
    assert(resource.acquire(resource.context,HANDLES+COUNT*4,&two));resource.release(resource.context,HANDLES+COUNT*4);
    for(unsigned i=0;i<COUNT;i++)if(i!=1)resource.release(resource.context,HANDLES+i*4);
    assert(gp_oem_resources_destroy(owner));assert(calls==releases+loads);
    data[0x5419cc]=63;w32(0x588afc,1280);w32(0x588b00,800);w32(0x5429d0,640);w32(0x5429d4,400);w32(0x53e010,7);
    gp_engine_view view;char error[256];assert(gp_oem_scene_read(&memory,1,1000,&view,error,sizeof error));
    assert(view.width==1280 && view.height==800 && view.palette==0x5419cc && view.origin_x==640 && view.origin_y==400 && view.depth_bias==7);
    gp_engine_view prior=view;w32(0x588afc,UINT32_MAX);assert(!gp_oem_scene_read(&memory,1,1000,&view,error,sizeof error));assert(!memcmp(&prior,&view,sizeof view));
    assert(!gp_oem_scene_read(&memory,0,1000,&view,error,sizeof error));
    puts("PASS original resource header bounds,pin/release balance,resident/loader contracts,content revisions,lease immutability,movement and scene-global binding");
}
