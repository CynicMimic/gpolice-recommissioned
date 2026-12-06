#include "engine_aux_primitives.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t memory[0x800000];
static int active,draws;
static gp_render_vertex last[4];
static int read_memory(void *context,uint32_t address,void *out,size_t bytes){
    (void)context;if(address>sizeof memory||bytes>sizeof memory-address)return 0;
    memcpy(out,memory+address,bytes);return 1;
}
static void put(uint32_t address,uint32_t value){
    assert(address<=sizeof memory-4);
    for(unsigned i=0;i<4;i++)memory[address+i]=(uint8_t)(value>>(i*8));
}
int gp_native_engine_view(gp_engine_view *view){
    if(!active)return 0;
    *view=(gp_engine_view){.read=read_memory};return 1;
}
const char *gp_render_error(void){return "unexpected draw failure";}
int gp_render_draw(gp_render_class kind,uint32_t texture,const gp_render_vertex *vertices,
                   size_t count,const uint32_t *indices,size_t index_count){
    static const uint32_t expected[]={0,1,2,0,2,3};
    assert(kind==GP_RENDER_UI&&texture==0&&count==4&&index_count==6);
    assert(!memcmp(indices,expected,sizeof expected));
    memcpy(last,vertices,sizeof last);draws++;return 1;
}
static gp_engine_aux_primitive decode(const gp_engine_aux_input *input,const gp_engine_rect *viewport,
                                      int extend,int alpha){
    gp_engine_aux_primitive out;char error[128]={0};
    assert(gp_engine_decode_aux(input,viewport,extend,alpha,&out,error,sizeof error));
    assert(!error[0]);return out;
}
static void invalid(gp_engine_aux_input *input,const gp_engine_rect *viewport){
    gp_engine_aux_primitive out,before;char error[128]={0};
    memset(&out,0xa5,sizeof out);before=out;
    assert(!gp_engine_decode_aux(input,viewport,0,1,&out,error,sizeof error));
    assert(error[0]&&!memcmp(&out,&before,sizeof out));
}
int main(void){
    gp_engine_rect viewport={11,-7,160,120};
    gp_engine_aux_input input={.entry=0x49efc8,
        .points={0xfff80004,0xfff80014,0xffe80014,0xffe80004},
        .arguments={0x00ab34cd,0xdeadbeef,128}};
    gp_engine_aux_primitive q=decode(&input,&viewport,0,1);
    assert(q.vertex_count==4&&q.index_count==6&&q.alpha_blend);
    assert(q.vertices[0].x==15&&q.vertices[0].y==4294967281.0f);
    assert(q.vertices[0].rgba[0]==52&&q.vertices[0].rgba[1]==205&&q.vertices[0].rgba[2]==0&&q.vertices[0].rgba[3]==171);
    for(unsigned i=1;i<4;i++)assert(!q.vertices[i].rgba[0]&&!q.vertices[i].rgba[3]);
    assert(!decode(&input,&viewport,0,0).alpha_blend);
    input.entry=0x4a00cc;input.x=(uint32_t)-3;input.y=2;input.width=12;input.height=9;
    const uint32_t args[]={63,0,5,0,32,63,1,128};memcpy(input.arguments,args,sizeof args);
    q=decode(&input,&viewport,0,1);
    assert(q.vertex_count==4&&q.alpha_blend);
    assert(q.vertices[0].x==11&&q.vertices[0].y==-5&&q.vertices[1].x==19&&q.vertices[2].y==3);
    assert(q.vertices[0].rgba[0]==252&&q.vertices[0].rgba[2]==20&&q.vertices[1].rgba[1]==128);
    input.arguments[6]=0;q=decode(&input,&viewport,1,1);
    assert(q.vertices[1].rgba[0]==252&&q.vertices[2].rgba[1]==128);
    assert(q.vertices[1].x==20&&q.vertices[2].y==4);
    input.x=160;assert(!decode(&input,&viewport,0,1).vertex_count);
    input.x=0;input.arguments[0]=64;invalid(&input,&viewport);input.arguments[0]=63;
    input.arguments[7]=256;invalid(&input,&viewport);input.arguments[7]=128;
    input.entry=0x49fa10;invalid(&input,&viewport);input.entry=0x4a00cc;
    gp_engine_rect invalid_view={0,0,0,120};invalid(&input,&invalid_view);

    /* The adapter reads source registers/stack and the original viewport.
     * The mock render sink checks its six indices and opaque alpha policy. */
    put(0x53e0b8,0x600000);put(0x60000c,0x601000);
    put(0x601008,11);put(0x60100c,(uint32_t)-7);
    put(0x601018,160);put(0x60101c,120);
    put(0x57969c,1);put(0x579604,1);
    put(0x700000,0x12345678);for(unsigned i=0;i<8;i++)put(0x700004+i*4,input.arguments[i]);
    assert(!gp_native_aux_primitive_entry(0x4a00cc,0,2,12,9,0x700000));
    active=1;assert(gp_native_aux_primitive_entry(0x4a00cc,0,2,12,9,0x700000));
    assert(draws==1&&last[0].x==11&&last[1].x==23&&last[0].rgba[3]==128);
    put(0x579604,0);assert(gp_native_aux_primitive_entry(0x4a00cc,0,2,12,9,0x700000));
    assert(draws==2&&last[0].rgba[3]==255&&last[3].rgba[3]==255);
    put(0x602000,0x00040002);put(0x602004,0x00040012);
    put(0x602008,0x00140012);put(0x60200c,0x00140002);
    put(0x700004,0x00010203);put(0x700008,0xdeadbeef);put(0x70000c,255);
    assert(gp_native_aux_primitive_entry(0x49efc8,0x602000,0x602004,0x602008,0x60200c,0x700000));
    assert(draws==3&&last[0].x==13&&last[0].y==4294967296.0f&&last[0].rgba[0]==2&&last[0].rgba[3]==255);
    puts("Auxiliary primitives: source decode, clipping, orientation, packed point semantics, alpha, invalid inputs, and register/stack adapter passed");
}
