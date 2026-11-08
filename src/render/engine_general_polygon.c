#include "engine_general_polygon.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int fail(char *error,size_t size,const char *reason) {
    if(error&&size)snprintf(error,size,"%s",reason);
    return 0;
}
static int bytes(const gp_engine_view *view,uint32_t address,void *out,size_t size) {
    return address<=UINT32_MAX-size&&view->read(view->context,address,out,size);
}
static int word(const gp_engine_view *view,uint32_t address,uint32_t *out) {
    uint8_t b[4];if(!bytes(view,address,b,4))return 0;
    *out=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
    return 1;
}
static float as_float(uint32_t value) {float result;memcpy(&result,&value,4);return result;}
static float bounded(float value,int limit) {
    if(value<0.f)return 0.f;
    if(value>=(float)limit)return (float)(limit-1);
    return value;
}
static int decode(const gp_engine_view *view,
    uint32_t record_address,int textured,float texture_scale_u,float texture_scale_v,
    float texture_offset_u,float texture_offset_v,
    gp_engine_general_polygon *out,char *error,size_t error_size,int gpu) {
    gp_engine_general_polygon next={0};
    uint32_t count,pointers,line_mode=0;
    if(!view||!view->read||!out||!record_address||view->width<1||
       view->height<1||view->width>16384||view->height>16384||
       !isfinite(texture_scale_u)||!isfinite(texture_scale_v)||
       !isfinite(texture_offset_u)||!isfinite(texture_offset_v)||
       !word(view,record_address,&count)||
       count>GP_ENGINE_FACE_VERTICES||record_address>UINT32_MAX-16||
       !word(view,record_address+16,&pointers)||(count&&!pointers))
        return fail(error,error_size,"Invalid 49F330 source record");
    next.source_count=count;
    next.no_draw=count<2;
    if(count==2){
        uint32_t polygon_mode;
        if(!word(view,0x57978cu,&polygon_mode))
            return fail(error,error_size,"Missing 49F330 two-point mode");
        line_mode=polygon_mode!=0;
    }
    for(uint32_t i=0;i<count;i++){
        uint32_t address,raw[8];gp_render_vertex *v=&next.face.vertices[i];
        if(pointers>UINT32_MAX-4*i||!word(view,pointers+4*i,&address)||
           !address||!bytes(view,address,raw,sizeof raw))
            return fail(error,error_size,"Unmapped 49F330 source vertex");
        next.source_vertex_addresses[i]=address;
        v->x=as_float(raw[0]);v->y=as_float(raw[1]);
        v->depth=as_float(raw[2]);v->reciprocal_w=as_float(raw[3]);
        if(v->depth==0.f){v->depth=1.f;next.zero_depth_count++;}
        if(!isfinite(v->x)||!isfinite(v->y)||!isfinite(v->depth)||
           !isfinite(v->reciprocal_w))
            return fail(error,error_size,"Nonfinite 49F330 source vertex");
        if(!gpu){v->x=bounded(v->x,view->width);v->y=bounded(v->y,view->height);}
        v->rgba[0]=(uint8_t)(raw[4]>>16);
        v->rgba[1]=(uint8_t)(raw[4]>>8);
        v->rgba[2]=(uint8_t)raw[4];
        v->rgba[3]=(uint8_t)(raw[4]>>24);
        v->u=textured?(float)((double)as_float(raw[6])*texture_scale_u+texture_offset_u):0.f;
        v->v=textured?(float)((double)as_float(raw[7])*texture_scale_v+texture_offset_v):0.f;
        if(!isfinite(v->u)||!isfinite(v->v))
            return fail(error,error_size,"Nonfinite 49F330 texture coordinates");
    }
    if(count==2&&!line_mode){
        uint32_t width_word;
        if(!word(view,0x5429d0u,&width_word))
            return fail(error,error_size,"Missing 49F330 two-point edge");
        float edge=(float)(int32_t)width_word;
        for(unsigned i=0;i<2;i++){
            uint32_t raw[8];unsigned source=i?0:1;
            if(!bytes(view,next.source_vertex_addresses[source],raw,sizeof raw))
                return fail(error,error_size,"Unmapped 49F330 widened source");
            gp_render_vertex *v=&next.face.vertices[2+i];
            float source_x=as_float(raw[0]);
            v->x=source_x+(edge<=source_x?-1.f:1.f);
            v->y=as_float(raw[1])+1.f;
            if(!gpu){v->x=bounded(v->x,view->width);v->y=bounded(v->y,view->height);}
            v->depth=as_float(raw[2])==0.f?1.f:as_float(raw[2]);
            v->reciprocal_w=as_float(raw[3]);
            v->rgba[0]=(uint8_t)(raw[4]>>16);v->rgba[1]=(uint8_t)(raw[4]>>8);
            v->rgba[2]=(uint8_t)raw[4];v->rgba[3]=(uint8_t)(raw[4]>>24);
            v->u=as_float(raw[6]);v->v=as_float(raw[7]);
            if(!isfinite(v->x)||!isfinite(v->y)||!isfinite(v->depth)||
               !isfinite(v->reciprocal_w)||!isfinite(v->u)||!isfinite(v->v))
                return fail(error,error_size,"Nonfinite 49F330 widened vertex");
        }
        count=4;
    }
    next.line_mode=line_mode;
    next.face.vertex_count=count;
    next.face.index_count=(line_mode||next.no_draw)?0:(count-2)*3;
    for(uint32_t i=0;i<next.face.index_count/3;i++){
        next.face.indices[i*3]=0;
        next.face.indices[i*3+1]=i+1;
        next.face.indices[i*3+2]=i+2;
    }
    *out=next;if(error&&error_size)error[0]=0;return 1;
}
int gp_engine_decode_general_polygon_49f330(const gp_engine_view *view,
    uint32_t record_address,int textured,float texture_scale_u,float texture_scale_v,
    float texture_offset_u,float texture_offset_v,
    gp_engine_general_polygon *out,char *error,size_t error_size) {
    return decode(view,record_address,textured,texture_scale_u,texture_scale_v,
        texture_offset_u,texture_offset_v,out,error,error_size,0);
}
int gp_engine_decode_general_polygon_49f330_for_gpu(const gp_engine_view *view,
    uint32_t record_address,int textured,float texture_scale_u,float texture_scale_v,
    float texture_offset_u,float texture_offset_v,
    gp_engine_general_polygon *out,char *error,size_t error_size) {
    return decode(view,record_address,textured,texture_scale_u,texture_scale_v,
        texture_offset_u,texture_offset_v,out,error,error_size,1);
}

int gp_engine_general_material_49f330(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache,const gp_engine_general_material_input *input,
    gp_engine_general_material_events *out) {
    gp_engine_material_state next;
    gp_engine_polygon_cache next_cache;
    gp_engine_general_material_events next_events={0};
#define EMIT(ID,VALUE) do { \
    gp_engine_material_event *event=&next_events.events[next_events.event_count++]; \
    event->id=(ID);event->value=(VALUE); \
    if(!gp_engine_material_apply(&next,event->id,event->value))return 0; \
} while(0)
    if(!state||!cache||!input||!out||
       (input->flags&3u)==3u||
       (input->alpha_state_id!=27&&input->alpha_state_id!=33))return 0;
    next=*state;next_cache=*cache;
    if(next.alpha_state_id!=input->alpha_state_id)return 0;
    if(next_cache.current_device_texture_token!=input->requested_device_token){
        EMIT(1,input->requested_device_token);
        next_cache.current_device_texture_token=input->requested_device_token;
    }
    uint32_t shade=(input->flags&3u)?2u:1u;
    EMIT(9,shade);
    if(shade==2)next_cache.current_state_word|=2u;
    else next_cache.current_state_word&=~2u;
    uint32_t alpha=(input->flags&0x10u)?1u:0u;
    EMIT(input->alpha_state_id,alpha);
    if(alpha)next_cache.current_state_word|=8u;
    else next_cache.current_state_word&=~8u;
    if(input->texture_key_flag){
        if(input->key_option==0){
            if(!(next_cache.current_state_word&4u)){
                EMIT(41,1);
                next_cache.current_state_word&=~4u;
            }
        }else if(!(next_cache.current_state_word&8u)){
            EMIT(input->alpha_state_id,1);
            next_cache.current_state_word|=8u;
        }
    }
    uint32_t perspective=(input->flags&4u)?1u:0u;
    EMIT(4,perspective);
    if(perspective)next_cache.current_state_word|=1u;
    else next_cache.current_state_word&=~1u;
    uint32_t filter=(input->flags&8u)&&(input->filter_option&1u)?2u:1u;
    EMIT(17,filter);EMIT(18,filter);
    if(filter==2)next_cache.current_state_word|=0x300u;
    else next_cache.current_state_word&=~0x300u;
    *state=next;*cache=next_cache;*out=next_events;
    return 1;
#undef EMIT
}
