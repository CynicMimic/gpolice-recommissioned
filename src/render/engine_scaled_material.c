#include "engine_scaled_material.h"
#include <stdio.h>

static int fail(char *error,size_t size,const char *message){
    if(error&&size)snprintf(error,size,"%s",message);
    return 0;
}
static void emit(gp_engine_scaled_material_result *out,uint32_t id,uint32_t value){
    out->events[out->event_count++]=(gp_engine_scaled_state_event){id,value};
}
int gp_engine_scaled_material_events(const gp_engine_scaled_material_input *in,
    gp_engine_scaled_material_result *out,char *error,size_t error_size){
    if(!in||!out||!((in->entry==0x49d0b4u)||(in->entry==0x49da44u)))
        return fail(error,error_size,"Invalid original scaled material entry or arguments");
    if(in->alpha_state_id!=27&&in->alpha_state_id!=33)
        return fail(error,error_size,"Unsupported original alpha state mode");
    gp_engine_scaled_material_result result={0};
    result.cache_word=in->cache_word;result.bound_texture=in->bound_texture;
    result.emits_quad=!!in->emits_quad;
    result.vertex_alpha=in->entry==0x49da44u?255:(in->orientation&1u)?128:255;
    if(result.emits_quad){
        if(result.bound_texture!=in->texture_binding){
            emit(&result,1,in->texture_binding);result.bound_texture=in->texture_binding;
        }
        if(in->entry==0x49d0b4u){
            if(result.cache_word&2u){emit(&result,9,1);result.cache_word&=~2u;}
        }else if(!(result.cache_word&2u)){
            emit(&result,9,2);result.cache_word|=2u;
        }
        /* 49DA44's gradient vertices retain FF alpha, but flag bit 0 still
         * supplies 80 to the OEM opacity-state decision. */
        unsigned effective=(in->opacity_enabled&&(in->orientation&1u))?128:255;
        if(effective==255){
            if(result.cache_word&8u){emit(&result,in->alpha_state_id,0);result.cache_word&=~8u;}
        }else if(!(result.cache_word&8u)){
            emit(&result,in->alpha_state_id,1);result.cache_word|=8u;
        }
        if(in->resource_flags6&1u){
            if(in->alpha_capability){
                if(!(result.cache_word&8u)){emit(&result,in->alpha_state_id,1);result.cache_word|=8u;}
            }else if(!(result.cache_word&4u)){
                emit(&result,41,1);result.cache_word|=4u;
            }
        }
    }
    *out=result;if(error&&error_size)error[0]=0;return 1;
}
