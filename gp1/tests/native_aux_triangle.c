#include "engine_aux_triangle.h"
#include "engine_material_state.h"
#include "engine_live_material.h"
#include "native_session.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static gp_engine_material_owner live;
static uint32_t words[13], draw_count, commit_count;
static int read_original(void *context,uint32_t address,void *out,size_t size) {
    uint32_t value;
    (void)context;
    if (size!=4) return 0;
    if (address==0x579604) value=1;
    else if (address>=0x1000 && address<=0x1030 && (address&3)==0)
        value=words[(address-0x1000)/4];
    else return 0;
    memcpy(out,&value,4);
    return 1;
}
int gp_native_engine_view(gp_engine_view *out) {
    *out=(gp_engine_view){.read=read_original};return 1;
}
gp_engine_material_owner *gp_native_material_owner(void) { return &live; }
void gp_native_material_commit(void) { ++commit_count; }
int gp_native_session_texture_for_token(uint32_t token,gp_engine_texture *out) {
    assert(token==77);*out=(gp_engine_texture){.texture=99};return 1;
}
int gp_native_material_draw(uint32_t texture,int keyed_texture,const gp_render_vertex *v,size_t n,
    const uint32_t *indices,size_t ni,float visibility,const uint8_t fog[3]) {
    assert(texture==99 && keyed_texture==0 && n==3 && ni==3 && visibility==1.f && !fog);
    assert(v[0].x==-7.f && v[2].y==90.f);
    assert(indices[0]==0 && indices[1]==1 && indices[2]==2);
    ++draw_count;return 1;
}
const char *gp_render_error(void) { return "mock draw error"; }

int main(void) {
    gp_engine_aux_triangle_input in={0};
    gp_engine_aux_triangle out={0};
    gp_engine_material_state state={0};
    gp_engine_polygon_cache cache={0x12340008,77};
    gp_engine_polygon_events events={0};
    in.x0=(uint32_t)-7;in.y0=12;in.x1=23;in.y1=(uint32_t)-31;
    in.stack_words[0]=65;in.stack_words[1]=90;
    in.stack_words[2]=17;in.stack_words[3]=34;in.stack_words[4]=51;
    in.stack_words[5]=68;in.stack_words[6]=85;in.stack_words[7]=102;
    in.stack_words[8]=119;in.stack_words[9]=136;in.stack_words[10]=153;
    in.stack_words[11]=255;
    assert(gp_engine_decode_aux_triangle_49fa10(&in,&out));
    assert(out.vertices[0].x==-7.f && out.vertices[0].y==12.f);
    assert(out.vertices[1].x==23.f && out.vertices[1].y==-31.f);
    assert(out.vertices[2].x==65.f && out.vertices[2].y==90.f);
    assert(out.vertices[0].v==0.f && out.vertices[1].v==0.1f &&
           out.vertices[2].u==0.1f && out.vertices[2].v==0.1f);
    assert(out.vertices[0].rgba[0]==17 && out.vertices[0].rgba[1]==34 &&
           out.vertices[0].rgba[2]==51 && out.vertices[0].rgba[3]==255);
    assert(out.vertices[2].rgba[0]==119 && out.vertices[2].rgba[1]==136 &&
           out.vertices[2].rgba[2]==153 && out.opacity_argument==255);
    assert(out.indices[0]==0 && out.indices[1]==1 && out.indices[2]==2);
    assert(!gp_engine_decode_aux_triangle_49fa10(NULL,&out));
    state.alpha_state_id=27;state.device_texture_token=77;
    state.known=GP_MS_TEXTURE;
    assert(gp_engine_material_aux_triangle_49fa10(&state,&cache,1,255,&events));
    assert(events.event_count==2 && events.events[0].id==9 &&
           events.events[0].value==2 && events.events[1].id==27 &&
           events.events[1].value==0);
    assert(cache.current_state_word==0x12340002 &&
           cache.current_device_texture_token==77 &&
           state.device_texture_token==77);
    assert(gp_engine_material_aux_triangle_49fa10(&state,&cache,1,90,&events));
    assert(events.event_count==1 && events.events[0].id==27 &&
           events.events[0].value==1 &&
           cache.current_state_word==0x1234000a);
    assert(gp_engine_material_aux_triangle_49fa10(&state,&cache,0,90,&events));
    assert(events.event_count==1 && events.events[0].value==0);
    words[0]=0;for(unsigned i=0;i<12;i++)words[i+1]=in.stack_words[i];
    live.initialized=1;live.state.alpha_state_id=27;
    live.state.device_texture_token=77;
    live.current.current_state_word=8;
    live.current.current_device_texture_token=77;
    assert(gp_native_aux_triangle_entry(in.x0,in.y0,in.x1,in.y1,0x1000));
    assert(draw_count==1 && commit_count==1);
    assert(live.current.current_state_word==2 &&
           live.current.current_device_texture_token==77);
    puts("49FA10 geometry and inherited material state passed");
    return 0;
}
