#include "native_shadow_collision.h"
#include "win32hle.h"

#include <limits.h>
#include <string.h>

enum { COORDINATE_LIMIT = 0x700000 };
static const int32_t down_direction[3]={0,-256,0};
static int valid_ray(uint32_t world,const int32_t origin[3],uint32_t distance){
    if(!origin||!distance||distance>200000||world>INT32_MAX)return 0;
    for(unsigned i=0;i<3;i++)
        if(origin[i]<-COORDINATE_LIMIT||origin[i]>COORDINATE_LIMIT)return 0;
    return (int64_t)origin[1]-(int64_t)distance>=-COORDINATE_LIMIT;
}
int gp_native_shadow_collision_query(void *context,const int32_t origin[3],
    uint32_t max_distance,GPShadowReceiverHit *out){
    uint32_t world,scratch,mark,guest_origin,guest_direction,guest_result;
    uint32_t saved_eax,saved_edx,saved_ebx,saved_ecx,arguments[2],result;
    uint8_t raw[26];int32_t drop;int16_t normal[3];int64_t length=0;
    GPShadowReceiverHit hit={0};
    if(!context||!out)return 0;
    memcpy(&world,context,4);
    if(!valid_ray(world,origin,max_distance)||
       !hle_vm_read(0x51e30cu,&scratch,4)||!scratch)return 0;
    mark=hle_scratch_mark();
    guest_origin=hle_scratch_copy(origin,12);
    guest_direction=hle_scratch_copy(down_direction,12);
    guest_result=hle_scratch(sizeof raw);
    if(!guest_origin||!guest_direction||!guest_result){
        hle_scratch_release(mark);return 0;
    }
    saved_eax=g_eax;saved_edx=g_edx;saved_ebx=g_ebx;saved_ecx=g_ecx;
    g_eax=world;g_edx=guest_origin;g_ebx=guest_direction;g_ecx=max_distance;
    arguments[0]=1;arguments[1]=guest_result;
    result=hle_call_guest(0x47fef4u,2,arguments);
    g_eax=saved_eax;g_edx=saved_edx;g_ebx=saved_ebx;g_ecx=saved_ecx;
    if(!result||!hle_vm_read(guest_result,raw,sizeof raw)){
        hle_scratch_release(mark);return 0;
    }
    hle_scratch_release(mark);
    memcpy(&drop,raw,4);memcpy(normal,raw+8,6);
    if(drop<0||(uint32_t)drop>max_distance||
       (normal[1]>-8192&&normal[1]<8192))return 0;
    for(unsigned i=0;i<3;i++)length+=(int64_t)normal[i]*normal[i];
    if(length<INT64_C(15000)*15000||length>INT64_C(18000)*18000)return 0;
    hit.y=origin[1]-drop;
    memcpy(hit.normal,normal,sizeof hit.normal);
    *out=hit;return 1;
}
