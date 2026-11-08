#include "engine_general_polygon.h"
#include "engine_live_material.h"
#include "native_session.h"
#include "oem_resources.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static float as_float(uint32_t value){float result;memcpy(&result,&value,4);return result;}
static int bytes(const gp_engine_view *view,uint32_t at,void *out,size_t size){
    return at<=UINT32_MAX-size&&view->read(view->context,at,out,size);
}
static int word(const gp_engine_view *view,uint32_t at,uint32_t *out){
    uint8_t b[4];if(!bytes(view,at,b,4))return 0;
    *out=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
    return 1;
}
static void reject_live(const char *reason) {
    fprintf(stderr,"[native-general-polygon] %s; refusing legacy graphics fallback\n",reason);
    abort();
}
static uint32_t checked_word(const gp_engine_view *view,uint32_t at) {
    uint32_t result;
    if(!word(view,at,&result))reject_live("Unmapped original polygon field");
    return result;
}
static void checked_write(const gp_oem_memory *memory,uint32_t at,uint32_t value) {
    if(!memory->write(memory->context,at,&value,4))
        reject_live("Cannot preserve original polygon source mutation");
}
int gp_native_general_polygon_entry(uint32_t record_address) {
    gp_engine_view view;
    gp_oem_memory memory;
    gp_engine_general_polygon geometry;
    gp_engine_general_material_input material={0};
    gp_engine_general_material_events events;
    gp_engine_material_owner *owner;
    gp_engine_texture texture={0};
    gp_engine_texture_slot_link link={0};
    char error[256];
    uint32_t wrapper,descriptor=0,handle=0,token=0;
    float scale_u=1.f,scale_v=1.f,offset_u=0.f,offset_v=0.f;
    if(!gp_native_engine_view(&view))return 0;
    memory=gp_oem_runtime_memory();
    if(!memory.read||!memory.write||!memory.call)
        reject_live("Original resource lifetime callbacks absent");
    if(!record_address||record_address>UINT32_MAX-16u)
        reject_live("Invalid original polygon record");
    view.width=(int32_t)checked_word(&view,0x588afcu);
    view.height=(int32_t)checked_word(&view,0x588b00u);
    wrapper=checked_word(&view,record_address+8u);
    if(wrapper){
        if(checked_word(&view,wrapper)&3u)
            descriptor=memory.call(memory.context,0x47f8b8u,wrapper);
        else{
            uint32_t descriptor_word=checked_word(&view,wrapper);
            uint8_t ref[2];
            descriptor=descriptor_word;
            if(descriptor<6u||!bytes(&view,descriptor-6u,ref,2))
                reject_live("Unmapped original direct TEX reference");
            uint16_t count=(uint16_t)((uint16_t)ref[0]|(uint16_t)ref[1]<<8);
            count++;
            ref[0]=(uint8_t)count;ref[1]=(uint8_t)(count>>8);
            if(!memory.write(memory.context,descriptor-6u,ref,2))
                reject_live("Cannot retain original direct TEX reference");
        }
        if(!descriptor)reject_live("Original texture wrapper did not resolve");
        uint32_t index=checked_word(&view,descriptor+4u)&0xffffu;
        uint32_t registration=0x5429e0u+index*72u;
        handle=checked_word(&view,registration);
        if(!gp_native_session_texture_link(handle,index,&link))
            reject_live("Original polygon registration ownership mismatch");
        token=link.device_token;
        if(!gp_native_session_texture(handle,&texture))
            reject_live("Original polygon texture unavailable");
        uint32_t slot=0x5694d0u+link.slot_index*24u;
        float width=as_float(checked_word(&view,slot+16u));
        float height=as_float(checked_word(&view,slot+20u));
        if(!isfinite(width)||!isfinite(height)||width==0.f||height==0.f)
            reject_live("Invalid original polygon texture dimensions");
        scale_u=(float)((double)as_float(checked_word(&view,registration+36u))/width);
        scale_v=(float)((double)as_float(checked_word(&view,registration+40u))/height);
        offset_u=(float)((double)as_float(checked_word(&view,registration+28u))/width);
        offset_v=(float)((double)as_float(checked_word(&view,registration+32u))/height);
        memory.call(memory.context,0x47f888u,wrapper);
    }
    if(!gp_engine_decode_general_polygon_49f330_for_gpu(&view,record_address,
          !!wrapper,scale_u,scale_v,offset_u,offset_v,
          &geometry,error,sizeof error))reject_live(error);
    for(uint32_t i=0;i<geometry.source_count;i++){
        uint32_t at=geometry.source_vertex_addresses[i];
        if(as_float(checked_word(&view,at+8u))==0.f)
            checked_write(&memory,at+8u,UINT32_C(0x3f800000));
    }
    if(geometry.source_count==2u&&!geometry.line_mode)
        checked_write(&memory,record_address,4u);
    owner=gp_native_material_owner();
    if(!owner)reject_live("Original polygon material owner absent");
    material.flags=checked_word(&view,record_address+4u);
    material.requested_device_token=token;
    material.texture_key_flag=descriptor?
        ((uint32_t)(checked_word(&view,descriptor+4u)>>16)&1u):0u;
    material.key_option=checked_word(&view,0x5796a0u);
    material.filter_option=checked_word(&view,0x57960cu);
    material.alpha_state_id=owner->state.alpha_state_id;
    if(!gp_engine_general_material_49f330(&owner->state,&owner->current,
                                          &material,&events))
        reject_live("Original polygon material transition unsupported");
    gp_native_material_commit();
    if(geometry.no_draw)return 1;
    if(geometry.line_mode){
        if(!gp_native_material_lines(geometry.face.vertices,2))
            reject_live(gp_render_error());
    }else if(!gp_native_material_draw_projected(texture.texture,!!(texture.flags&1),geometry.face.vertices,
               geometry.face.vertex_count,geometry.face.indices,
               geometry.face.index_count,1.f,NULL))
        reject_live(gp_render_error());
    return 1;
}
