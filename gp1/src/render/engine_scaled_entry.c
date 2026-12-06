#include "engine_scaled_entry.h"
#include "engine_quad_family.h"
#include "engine_scaled_material.h"
#include "engine_live_material.h"
#include "native_session.h"
#include "frontend_background.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

static void reject(const char *message){
    fprintf(stderr,"[native-render] %s; refusing legacy graphics fallback\n",message);
    abort();
}
static uint32_t word(const gp_engine_view *view,uint32_t address){
    uint8_t b[4];
    if(!view->read(view->context,address,b,4))reject("Unmapped original scaled quad input");
    return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
}
int gp_native_scaled_entry(uint32_t entry,uint32_t handle,uint32_t sx,
    uint32_t sy,uint32_t source_width,uint32_t stack){
    if(entry!=0x49d0b4u&&entry!=0x49da44u)reject("Unknown original scaled quad entry");
    gp_engine_view view;
    if(!gp_native_engine_view(&view))return 0;
    if(stack>UINT32_MAX-(entry==0x49da44u?39u:27u))
        reject("Invalid original scaled quad argument stack");
    gp_engine_scaled_quad quad={.source_x=(int32_t)sx,.source_y=(int32_t)sy,
        .source_width=(int32_t)source_width,
        .source_height=(int32_t)word(&view,stack+4),
        .x=(int32_t)word(&view,stack+8),.y=(int32_t)word(&view,stack+12),
        .width=(int32_t)word(&view,stack+16),
        .height=(int32_t)word(&view,stack+20),
        .orientation=word(&view,stack+24)};
    if(entry==0x49da44u){
        quad.top_rgb=word(&view,stack+32);
        quad.bottom_rgb=word(&view,stack+36);
    }
    uint32_t surface=word(&view,0x53e0b8);
    if(!surface||surface>UINT32_MAX-15u)reject("Invalid original scaled quad surface");
    uint32_t viewport=word(&view,surface+12);
    if(!viewport||viewport>UINT32_MAX-31u)reject("Invalid original scaled quad viewport");
    gp_engine_rect rectangle={(int32_t)word(&view,viewport+8),
        (int32_t)word(&view,viewport+12),(int32_t)word(&view,viewport+24),
        (int32_t)word(&view,viewport+28)};
    gp_engine_texture texture;
    if(!gp_native_session_texture(handle,&texture))reject("Unregistered original scaled quad image");
    gp_engine_quad_result decoded;char error[256];
    if(!gp_engine_decode_scaled_quad(entry,&quad,&rectangle,texture.width,
        texture.height,texture.flags,!!word(&view,0x579604),
        !!word(&view,0x5796a0),&decoded,error,sizeof error)){
        fprintf(stderr,"[native-render] scaled entry=%08x handle=%08x TEX=%ux%u/%04x source=%d,%d,%d,%d destination=%d,%d,%d,%d orientation=%08x viewport=%d,%d,%d,%d\n",
            entry,handle,texture.width,texture.height,texture.flags,
            quad.source_x,quad.source_y,quad.source_width,quad.source_height,
            quad.x,quad.y,quad.width,quad.height,quad.orientation,
            rectangle.x,rectangle.y,rectangle.width,rectangle.height);
        reject(error);
    }
    if(!decoded.face.index_count)return 1;
    gp_engine_texture_slot_link link;
    if(!gp_native_session_texture_link(handle,0,&link))
        reject("Scaled quad registration ownership mismatch");
    gp_engine_material_owner *owner=gp_native_material_owner();
    if(!owner)reject("Scaled quad material owner absent");
    gp_engine_scaled_material_input input={.entry=entry,.emits_quad=1,
        .cache_word=owner->current.current_state_word,
        .bound_texture=owner->current.current_device_texture_token,
        .texture_binding=link.device_token,.resource_flags6=(uint8_t)texture.flags,
        .opacity_enabled=word(&view,0x579604),.orientation=quad.orientation,
        .alpha_capability=word(&view,0x5796a0),
        .alpha_state_id=owner->state.alpha_state_id};
    gp_engine_scaled_material_result result;
    if(!gp_engine_scaled_material_events(&input,&result,error,sizeof error))reject(error);
    for(size_t i=0;i<result.event_count;i++)
        if(!gp_engine_material_apply(&owner->state,result.events[i].id,
                                      result.events[i].value))
            reject("Invalid original scaled quad material transition");
    owner->current.current_state_word=result.cache_word;
    owner->current.current_device_texture_token=result.bound_texture;
    gp_native_material_commit();
    if(!decoded.blend_enabled)
        for(size_t i=0;i<decoded.face.vertex_count;i++)
            decoded.face.vertices[i].rgba[3]=255;
    /* Exact OEM loading owner cells, ordinary nonrotated full-tile request.
     * Run original material transitions first; only replace submitted imagery. */
    if(entry==0x49d0b4u&&texture.width==128&&texture.height==128&&texture.flags==1&&
       quad.source_x==0&&quad.source_y==1&&quad.source_width==127&&quad.source_height==127&&
       !quad.orientation&&gp_frontend_loading_draw(handle))return 1;
    if(!gp_native_material_draw(texture.texture,!!(texture.flags&1),decoded.face.vertices,
        decoded.face.vertex_count,decoded.face.indices,decoded.face.index_count,
        1,NULL))reject("Native scaled quad draw failed");
    return 1;
}
