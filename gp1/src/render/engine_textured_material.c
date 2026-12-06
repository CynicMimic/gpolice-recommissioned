#include "engine_textured_material.h"
#include <stdio.h>

static int fail(char *error,size_t size,const char *message){
    if(error&&size)snprintf(error,size,"%s",message);
    return 0;
}
static int emit(gp_engine_textured_material_result *out,uint32_t id,uint32_t value){
    if(out->event_count==GP_ENGINE_TEXTURED_STATE_EVENTS)return 0;
    out->events[out->event_count++]=(gp_engine_textured_state_event){id,value};return 1;
}
static int pair(gp_engine_textured_material_result *out,uint32_t src,uint32_t dst){
    return emit(out,19,src)&&emit(out,20,dst);
}
static uint32_t set_byte(uint32_t word,unsigned shift,uint8_t value){
    return (word&~(255u<<shift))|((uint32_t)value<<shift);
}
int gp_engine_textured_material_events(const gp_engine_textured_material_input *in,
    gp_engine_textured_material_result *out,char *error,size_t error_size){
    if(!in||!out)return fail(error,error_size,"Missing original textured material state");
    const int linked_lit=in->entry==0x498430||in->entry==0x498440;
    gp_engine_textured_material_input normalized=*in;
    if(linked_lit||in->entry==0x49a668||in->entry==0x49a678){
        normalized.entry=(in->entry==0x498440||in->entry==0x49a678)?0x49b5f4:0x49b5e4;
        in=&normalized;
    }
    if(in->entry!=0x499138&&in->entry!=0x499608&&in->entry!=0x49b5e4&&in->entry!=0x49b5f4)
        return fail(error,error_size,"Unknown original textured material entry");
    if(in->polygon_count>65535)return fail(error,error_size,"Invalid original polygon count");
    if(in->alpha_state_id!=27&&in->alpha_state_id!=33)
        return fail(error,error_size,"Unsupported original alpha state mode");
    if((in->entry==0x499608||in->entry==0x49b5f4)&&in->opacity>255)
        return fail(error,error_size,"Invalid original opacity");
    gp_engine_textured_material_result result={0};
    result.cache_word=in->cache_word;result.bound_texture=in->bound_texture;
    result.vertex_alpha=(uint8_t)((in->entry==0x499608||in->entry==0x49b5f4)?in->opacity:255);
    if(in->polygon_count<3){*out=result;if(error&&error_size)error[0]=0;return 1;}
    if(result.bound_texture!=in->texture_binding){
        if(!emit(&result,1,in->texture_binding))return fail(error,error_size,"Too many original material events");
        result.bound_texture=in->texture_binding;
    }
    if(!linked_lit&&(result.cache_word&2)){
        if(!emit(&result,9,1))return fail(error,error_size,"Too many original material events");
        result.cache_word&=~2u;
    }
    if(in->entry==0x499138){
        if(result.cache_word&8){
            if(!emit(&result,in->alpha_state_id,0))return fail(error,error_size,"Too many original material events");
            result.cache_word&=~8u;
        }
        if(in->face_flags6&1){
            if(in->alpha_capability){
                if(!(result.cache_word&8)){
                    if(!emit(&result,in->alpha_state_id,1))return fail(error,error_size,"Too many original material events");
                    result.cache_word|=8;
                }
            }else if(!(result.cache_word&4)){
                if(!emit(&result,41,1))return fail(error,error_size,"Too many original material events");
                result.cache_word|=4;
            }
        }
    }else{
        /* 499608 tests only the general opacity gate here. 49BC80 also
         * compares its wrapper-provided alpha with 255. */
        int shared=in->entry==0x49b5e4||in->entry==0x49b5f4;
        if(shared){
            uint32_t alpha=in->opacity_enabled?result.vertex_alpha:255u;
            if(alpha==255){
                if(result.cache_word&8){
                    if(!emit(&result,in->alpha_state_id,0))return fail(error,error_size,"Too many original material events");
                    result.cache_word&=~8u;
                }
            }else if(!(result.cache_word&8)){
                if(!emit(&result,in->alpha_state_id,1))return fail(error,error_size,"Too many original material events");
                result.cache_word|=8;
            }
            if(!linked_lit&&(in->face_flags6&1)){
                if(in->alpha_capability){
                    if(!(result.cache_word&8)){
                        if(!emit(&result,in->alpha_state_id,1))return fail(error,error_size,"Too many original material events");
                        result.cache_word|=8;
                    }
                }else if(!(result.cache_word&4)){
                    if(!emit(&result,41,1))return fail(error,error_size,"Too many original material events");
                    result.cache_word|=4;
                }
            }
        }else if(in->opacity_enabled&&!(result.cache_word&8)){
            if(!emit(&result,in->alpha_state_id,1))return fail(error,error_size,"Too many original material events");
            result.cache_word|=8;
        }
        uint32_t candidate=set_byte(result.cache_word,8,
            (uint8_t)(((result.cache_word>>8)|8u)&~4u));
        if(in->texture_flags5&0x70){
            if((in->texture_flags5&0x20)&&(result.cache_word&0x400)){
                if(!pair(&result,in->blend_primary_src,in->blend_primary_dst))return fail(error,error_size,"Too many original material events");
                result.cache_word=candidate;
            }
            if((in->texture_flags5&0x10)&&(result.cache_word&0x800)){
                if(!pair(&result,in->blend_secondary_src,in->blend_secondary_dst))return fail(error,error_size,"Too many original material events");
                uint8_t upper=(uint8_t)(result.cache_word>>8);
                result.cache_word=set_byte(result.cache_word,8,(uint8_t)((upper&~12u)|4u));
            }
            if((in->texture_flags5&0x40)&&(result.cache_word&0x10)){
                if(!emit(&result,33,0))return fail(error,error_size,"Too many original material events");
                result.cache_word&=~16u;
            }
        }else if((in->desired_word&0xc10)!=(result.cache_word&0xc10)){
            if(in->desired_word&0x800){
                if(!pair(&result,in->blend_primary_src,in->blend_primary_dst))return fail(error,error_size,"Too many original material events");
                result.cache_word=candidate;
            }
            if(in->desired_word&0x400){
                if(!pair(&result,in->blend_secondary_src,in->blend_secondary_dst))return fail(error,error_size,"Too many original material events");
                uint8_t upper=(uint8_t)(result.cache_word>>8);
                result.cache_word=set_byte(result.cache_word,8,(uint8_t)((upper|4u)&~8u));
            }
            if(in->desired_word&0x10){
                if(!emit(&result,33,1))return fail(error,error_size,"Too many original material events");
                result.cache_word|=16u;
            }
        }
    }
    /* 4988E0 emits blend-mode changes before its keyed-texture and flat
     * shade transitions. 49ADE0 uses the common family's early shade order. */
    if(linked_lit){
        if(in->face_flags6&1){
            if(in->alpha_capability){
                if(!(result.cache_word&8)){
                    if(!emit(&result,in->alpha_state_id,1))return fail(error,error_size,"Too many original material events");
                    result.cache_word|=8;
                }
            }else if(!(result.cache_word&4)){
                if(!emit(&result,41,1))return fail(error,error_size,"Too many original material events");
                result.cache_word|=4;
            }
        }
        if(result.cache_word&2){
            if(!emit(&result,9,1))return fail(error,error_size,"Too many original material events");
            result.cache_word&=~2u;
        }
    }
    result.emits_fan=1;*out=result;
    if(error&&error_size)error[0]=0;
    return 1;
}
