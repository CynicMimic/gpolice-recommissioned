#include "engine_scaled_entry.h"
#include "engine_live_material.h"
#include "engine_geometry.h"
#include "native_session.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned loading_calls;
int gp_frontend_loading_draw(uint32_t handle){assert(handle==0x600000);loading_calls++;return 1;}
static uint8_t memory[0x600000];
static gp_engine_material_owner owner;
static gp_render_vertex drawn[4];
static uint32_t event_id[4],event_value[4];
static unsigned event_count,commits,draws;
static gp_engine_texture texture={19,64,64,0,1};
static int read_memory(void *context,uint32_t address,void *out,size_t size){
    (void)context;if(address>sizeof memory||size>sizeof memory-address)return 0;
    memcpy(out,memory+address,size);return 1;
}
static void put(uint32_t address,uint32_t value){
    assert(address<=sizeof memory-4);
    for(unsigned i=0;i<4;i++)memory[address+i]=(uint8_t)(value>>(8*i));
}
int gp_native_engine_view(gp_engine_view *out){
    *out=(gp_engine_view){.read=read_memory,.width=640,.height=480};return 1;
}
int gp_native_session_texture(uint32_t handle,gp_engine_texture *out){
    if(handle!=0x600000)return 0;
    *out=texture;return 1;
}
int gp_native_session_texture_link(uint32_t handle,uint32_t index,
    gp_engine_texture_slot_link *out){
    if(handle!=0x600000||index)return 0;
    *out=(gp_engine_texture_slot_link){.owner_handle=handle,
        .registration_index=1,.slot_index=1,.device_token=0x71000000};return 1;
}
gp_engine_material_owner *gp_native_material_owner(void){return &owner;}
int gp_engine_material_apply(gp_engine_material_state *state,uint32_t id,uint32_t value){
    (void)state;assert(event_count<4);event_id[event_count]=id;
    event_value[event_count++]=value;return 1;
}
void gp_native_material_commit(void){commits++;}
int gp_native_material_draw(uint32_t gpu,int keyed_texture,const gp_render_vertex *vertices,size_t count,
    const uint32_t *indices,size_t index_count,float visibility,const uint8_t fog[3]){
    assert(gpu==19&&keyed_texture==!!(texture.flags&1)&&count==4&&indices&&index_count==6&&visibility==1&&fog==NULL);
    memcpy(drawn,vertices,sizeof drawn);draws++;return 1;
}
static void reset_owner(uint32_t cache_word){
    memset(&owner,0,sizeof owner);owner.initialized=1;
    owner.state.alpha_state_id=27;owner.current.current_state_word=cache_word;
    event_count=commits=draws=0;memset(drawn,0,sizeof drawn);
}
static void stack_base(void){
    memset(memory,0,sizeof memory);
    put(0x53e0b8,0x580000);put(0x58000c,0x580100);
    put(0x580108,0);put(0x58010c,0);put(0x580118,100);put(0x58011c,80);
    put(0x579604,1);put(0x5796a0,1);
    put(0x590004,12);put(0x590008,10);put(0x59000c,10);
    put(0x590010,20);put(0x590014,12);put(0x590018,1);
    put(0x590020,0x123456);put(0x590024,0x789abc);
}
int main(void){
    stack_base();reset_owner(2);
    assert(gp_native_scaled_entry(0x49d0b4,0x600000,1,2,20,0x590000));
    assert(event_count==3&&event_id[0]==1&&event_value[0]==0x71000000&&
        event_id[1]==9&&event_value[1]==1&&event_id[2]==27&&event_value[2]==1);
    assert(owner.current.current_state_word==8&&
        owner.current.current_device_texture_token==0x71000000);
    assert(commits==1&&draws==1&&drawn[0].rgba[3]==128);
    put(0x590008,150);reset_owner(2);
    assert(gp_native_scaled_entry(0x49d0b4,0x600000,1,2,20,0x590000));
    assert(!event_count&&!commits&&!draws&&owner.current.current_state_word==2);
    put(0x590008,10);put(0x590018,0);reset_owner(0);
    assert(gp_native_scaled_entry(0x49da44,0x600000,1,2,20,0x590000));
    assert(event_count==2&&event_id[0]==1&&event_id[1]==9&&event_value[1]==2);
    assert(owner.current.current_state_word==2&&commits==1&&draws==1);
    assert(drawn[0].rgba[3]==255&&drawn[2].rgba[3]==255);
    assert(drawn[0].rgba[0]!=drawn[2].rgba[0]||
           drawn[0].rgba[1]!=drawn[2].rgba[1]||
           drawn[0].rgba[2]!=drawn[2].rgba[2]);
    assert(!loading_calls);
    texture.width=texture.height=128;texture.flags=1;
    stack_base();reset_owner(0);put(0x590004,127);put(0x590018,0);
    assert(gp_native_scaled_entry(0x49d0b4,0x600000,0,1,127,0x590000));
    assert(loading_calls==1&&commits==1&&draws==0);
    /* Exact tuple from the normal-play SIGABRT, across the live adapter. */
    texture.width=texture.height=128;texture.flags=0x145;
    stack_base();reset_owner(0);
    put(0x580118,3199);put(0x58011c,1999);
    put(0x590004,131);put(0x590008,490);put(0x59000c,533);
    put(0x590010,639);put(0x590014,550);put(0x590018,0x63);
    assert(gp_native_scaled_entry(0x49d0b4,0x600000,0,(uint32_t)-4,127,0x590000));
    assert(draws==1&&commits==1&&loading_calls==1);
    assert(drawn[0].x==490&&drawn[0].y==533&&drawn[2].x==1129&&drawn[2].y==1083);
    assert(drawn[0].u==127.f/128&&drawn[0].v==-4.f/128);
    assert(drawn[2].u==0&&drawn[2].v==127.f/128&&drawn[0].rgba[3]==128);
    puts("Loading replacement guard/material commit; native scaled entry ABI, ordered state, clipped no-draw and gradient passed");
    return 0;
}
