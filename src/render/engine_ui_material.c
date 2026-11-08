#include "engine_ui_material.h"
#include <stdio.h>

static int fail(char *error,size_t size,const char *message){
    if(error&&size)snprintf(error,size,"%s",message);
    return 0;
}
static void emit(gp_engine_ui_material_result *out,uint32_t id,uint32_t value){
    out->events[out->event_count++]=(gp_engine_ui_state_event){id,value};
}
int gp_engine_ui_material_events(const gp_engine_ui_material_input *in,
    gp_engine_ui_material_result *out,char *error,size_t error_size){
    if(!in||!out)return fail(error,error_size,"Missing original UI material state");
    if(in->entry!=0x49c2d4&&in->entry!=0x49c778&&in->entry!=0x49e480)
        return fail(error,error_size,"Unknown original UI material entry");
    if(in->entry==0x49c2d4&&!in->emits_quad)
        return fail(error,error_size,"49C2D4 original always emits a quad");
    if(in->alpha_state_id!=27&&in->alpha_state_id!=33)
        return fail(error,error_size,"Unsupported original alpha state mode");
    gp_engine_ui_material_result r={0};
    r.cache_word=in->cache_word;r.bound_texture=in->bound_texture;
    r.emits_quad=!!in->emits_quad;
    r.vertex_alpha=(uint8_t)(in->entry==0x49c778?
        ((in->sprite_flags&1)&&in->opacity_enabled?128:255):in->alpha);
    if(!r.emits_quad){*out=r;if(error&&error_size)error[0]=0;return 1;}
    if(r.bound_texture!=in->texture_binding){
        emit(&r,1,in->texture_binding);r.bound_texture=in->texture_binding;
    }
    if(r.cache_word&2){emit(&r,9,1);r.cache_word&=~2u;}
    /* 49C2D4 and 49E480 force effective alpha to FF if opacity is off.
     * 49C778 already applies that gate while selecting 80 versus FF above. */
    /* The OEM packs only the low alpha byte into vertex colour, but its
     * material gate compares the full caller dword with 0xff. */
    uint32_t effective=in->entry==0x49c778?r.vertex_alpha:
        in->opacity_enabled?in->alpha:255;
    if(effective==255){
        if(r.cache_word&8){emit(&r,in->alpha_state_id,0);r.cache_word&=~8u;}
    }else if(!(r.cache_word&8)){
        emit(&r,in->alpha_state_id,1);r.cache_word|=8u;
    }
    if(in->resource_flags6&1){
        if(in->alpha_capability){
            if(!(r.cache_word&8)){emit(&r,in->alpha_state_id,1);r.cache_word|=8u;}
        }else if(!(r.cache_word&4)){
            emit(&r,41,1);r.cache_word|=4u;
        }
    }
    *out=r;if(error&&error_size)error[0]=0;return 1;
}
