#include "engine_general_polygon.h"
#include "engine_live_material.h"
#include "native_session.h"
#include "oem_resources.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned char *arena;
static gp_engine_material_owner owner;
static unsigned draws,lines,commits;
static int read_mem(void *context,uint32_t at,void *out,size_t size){
    (void)context;if(at>0x7fffffu||size>0x800000u-at)return 0;
    memcpy(out,arena+at,size);return 1;
}
static int write_mem(void *context,uint32_t at,const void *data,size_t size){
    (void)context;if(at>0x7fffffu||size>0x800000u-at)return 0;
    memcpy(arena+at,data,size);return 1;
}
static uint32_t original_call(void *context,uint32_t at,uint32_t argument){
    (void)context;(void)at;(void)argument;abort();
}
static void put(uint32_t at,uint32_t value){memcpy(arena+at,&value,4);}
static uint32_t get(uint32_t at){uint32_t value;memcpy(&value,arena+at,4);return value;}
static uint32_t bits(float value){uint32_t result;memcpy(&result,&value,4);return result;}
gp_oem_memory gp_oem_runtime_memory(void){return (gp_oem_memory){NULL,read_mem,write_mem,original_call};}
int gp_native_engine_view(gp_engine_view *out){
    *out=(gp_engine_view){.read=read_mem,.width=640,.height=480};return 1;
}
gp_engine_material_owner *gp_native_material_owner(void){return &owner;}
void gp_native_material_commit(void){commits++;}
int gp_native_session_texture_link(uint32_t handle,uint32_t index,gp_engine_texture_slot_link *out){
    (void)handle;(void)index;(void)out;abort();
}
int gp_native_session_texture(uint32_t handle,gp_engine_texture *out){
    (void)handle;(void)out;abort();
}
int gp_native_material_draw_projected(uint32_t texture,int keyed_texture,const gp_render_vertex *vertices,size_t count,
    const uint32_t *indices,size_t index_count,float visibility,const uint8_t fog[3]){
    assert(texture==0&&keyed_texture==0&&visibility==1.f&&!fog);
    assert(vertices[0].depth==1.f&&vertices[0].x==-10.f);
    assert(count==3||count==4);assert(index_count==(count-2)*3);
    assert(indices[0]==0&&indices[1]==1&&indices[2]==2);
    if(count==4)assert(vertices[2].x==31.f&&vertices[3].x==-9.f);
    draws++;return 1;
}
int gp_native_material_lines(const gp_render_vertex *vertices,size_t count){
    assert(count==2&&vertices[0].x==-10.f&&vertices[1].x==30.f);
    lines++;return 1;
}
const char *gp_render_error(void){return "mock draw error";}
static void source(unsigned count,unsigned mode){
    put(0x600000,count);put(0x600004,0);put(0x600008,0);put(0x600010,0x600100);
    put(0x57978c,mode);
    for(unsigned i=0;i<count;i++){
        uint32_t at=0x601000+32*i;put(0x600100+4*i,at);
        put(at,bits(i?30.f:-10.f));put(at+4,bits(20.f+i*10.f));
        put(at+8,bits(i?0.5f:0.f));put(at+12,bits(1.f));
        put(at+16,0xff123456);put(at+24,bits(0.f));put(at+28,bits(0.f));
    }
    owner.current=(gp_engine_polygon_cache){.current_state_word=2,
        .current_device_texture_token=0};
    owner.state.alpha_state_id=27;
}
static void projected_edge(void){
    source(3,1);
    put(0x601000+4,bits(-30.f));
    put(0x601040,bits(700.f));put(0x601040+4,bits(520.f));
    put(0x601000+24,bits(0.1f));put(0x601040+24,bits(0.9f));
    put(0x601000+28,bits(0.2f));put(0x601040+28,bits(0.8f));
    put(0x601000+12,bits(0.25f));put(0x601040+12,bits(0.75f));
    gp_engine_view view={.read=read_mem,.width=640,.height=480};
    gp_engine_general_polygon original,gpu;char error[128];
    assert(gp_engine_decode_general_polygon_49f330(&view,0x600000,1,1.f,1.f,0.f,0.f,&original,error,sizeof error));
    assert(gp_engine_decode_general_polygon_49f330_for_gpu(&view,0x600000,1,1.f,1.f,0.f,0.f,&gpu,error,sizeof error));
    assert(original.face.vertices[0].x==0.f&&original.face.vertices[0].y==0.f);
    assert(original.face.vertices[2].x==639.f&&original.face.vertices[2].y==479.f);
    assert(gpu.face.vertices[0].x==-10.f&&gpu.face.vertices[0].y==-30.f);
    assert(gpu.face.vertices[2].x==700.f&&gpu.face.vertices[2].y==520.f);
    for(unsigned i=0;i<3;i++){
        assert(gpu.face.vertices[i].u==original.face.vertices[i].u);
        assert(gpu.face.vertices[i].v==original.face.vertices[i].v);
        assert(gpu.face.vertices[i].depth==original.face.vertices[i].depth);
        assert(gpu.face.vertices[i].reciprocal_w==original.face.vertices[i].reciprocal_w);
    }
    assert(gpu.face.index_count==3&&gpu.face.indices[0]==0&&gpu.face.indices[1]==1&&gpu.face.indices[2]==2);
}
int main(void){
    arena=calloc(1,0x800000);assert(arena);
    put(0x588afc,640);put(0x588b00,480);put(0x5429d0,640);
    put(0x5796a0,1);put(0x57960c,0);
    source(3,1);assert(gp_native_general_polygon_entry(0x600000));
    assert(draws==1&&lines==0&&commits==1);
    assert(get(0x601008)==bits(1.f));
    source(2,0);assert(gp_native_general_polygon_entry(0x600000));
    assert(draws==2&&lines==0&&commits==2&&get(0x600000)==4);
    source(2,1);assert(gp_native_general_polygon_entry(0x600000));
    assert(draws==2&&lines==1&&commits==3&&get(0x600000)==2);
    projected_edge();
    free(arena);puts("Native 49F330 GPU projected edges, OEM clamp, fan, widened quad, line and source mutations passed");
}
