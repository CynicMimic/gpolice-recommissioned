#include "engine_texture_registration.h"
#include <string.h>

static uint32_t word(const uint8_t *p){
    return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
static void put(uint8_t *p,uint32_t value){
    p[0]=(uint8_t)value;p[1]=(uint8_t)(value>>8);
    p[2]=(uint8_t)(value>>16);p[3]=(uint8_t)(value>>24);
}

int gp_engine_texture_registration_apply(
    const gp_engine_texture_registration_input *input,
    gp_engine_texture_record *records,size_t capacity,uint32_t *count,
    gp_engine_texture_registration_result *result){
    if(!input || !records || !count || !result || !input->owner_handle ||
       !capacity || *count>=capacity)return 0;
    uint32_t index=0;
    for(uint32_t i=1;i<=*count;i++)if(word(records[i].bytes)==input->owner_handle){
        index=i;break;
    }
    int created=index==0;
    if(created){
        if((size_t)*count+1>=capacity)return 0;
        index=*count+1;
        uint8_t *r=records[index].bytes;
        memset(r,0,GP_ENGINE_TEXTURE_RECORD_BYTES);
        put(r,input->owner_handle);
        put(r+8,1);
        put(r+16,0);
        uint32_t width=(uint32_t)input->descriptor[0]|(uint32_t)input->descriptor[1]<<8;
        uint32_t height=(uint32_t)input->descriptor[2]|(uint32_t)input->descriptor[3]<<8;
        float wf=(float)width,hf=(float)height;
        memcpy(r+28,&wf,4);memcpy(r+32,&hf,4);
        *count=index;
    }
    uint8_t *r=records[index].bytes;
    put(r+20,(input->mode_flags&0x20)?1:2);
    uint8_t f6=input->descriptor[6],f7=input->descriptor[7];
    if((f6&0x20) || input->force_flag)r[4]|=1;
    if(f6&0x40)r[5]|=1;
    if(f7&2)r[5]|=0x10;
    if(f7&4)r[5]|=0x20;
    if(f7&8)r[5]|=0x40;
    if(f6&1)r[4]|=2;
    if(f6&0x10){put(r+20,2);r[4]|=4;}
    result->index=index;result->created=created;
    return 1;
}
