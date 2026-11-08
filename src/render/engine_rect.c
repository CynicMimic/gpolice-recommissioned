/* Direct native49FD04 rectangle semantics, from original engine arguments. */
#include "engine_rect.h"
#include "engine_live_material.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(char *error,size_t size,const char *message) {
    if(error && size)snprintf(error,size,"%s",message);
    return 0;
}
static int64_t signed_word(uint32_t value) {
    return value<=INT32_MAX?(int64_t)value:(int64_t)value-INT64_C(4294967296);
}
int gp_engine_decode_rectangle(const gp_engine_rectangle_input *input,
                              const gp_engine_rect *viewport,int extend_endpoints,
                              int alpha_enabled,gp_engine_rectangle *out,char *error,size_t error_size) {
    if(!input || !viewport || !out || viewport->width<1 || viewport->height<1 ||
       viewport->width>16384 || viewport->height>16384)
        return fail(error,error_size,"Invalid original rectangle viewport or arguments");
    uint32_t x=input->x,y=input->y,width=input->width,height=input->height;
    /* Match the original signed comparisons and32-bit arithmetic explicitly,
     * including negative-origin trimming before right/bottom clipping. */
    if(signed_word(x)<0){width+=x;x=0;}
    if(signed_word(y)<0){height+=y;y=0;}
    uint32_t right_limit=(uint32_t)viewport->width+1,bottom_limit=(uint32_t)viewport->height+1;
    if(signed_word(x+width)>right_limit)width=right_limit-x;
    if(signed_word(y+height)>bottom_limit)height=bottom_limit-y;
    gp_engine_rectangle result={0};
    if(signed_word(width)<=0 || signed_word(height)<=0) {
        *out=result;if(error && error_size)error[0]=0;return 1;
    }
    for(unsigned i=0;i<3;i++)if(input->rgba[i]>63)return fail(error,error_size,"Original rectangle colour exceeds RGB6");
    if(input->rgba[3]>255)return fail(error,error_size,"Original rectangle opacity exceeds alpha8");
    if(extend_endpoints){++width;++height;}
    x+=(uint32_t)viewport->x;y+=(uint32_t)viewport->y;
    uint32_t right=x+width-1,bottom=y+height-1;
    float x0=(float)signed_word(x),y0=(float)signed_word(y);
    float x1=(float)signed_word(right),y1=(float)signed_word(bottom);
    result.vertices[0]=(gp_render_vertex){x0,y0,1,1,0,0,{0}};
    result.vertices[1]=(gp_render_vertex){x1,y0,1,1,0,0,{0}};
    result.vertices[2]=(gp_render_vertex){x1,y1,1,1,0,0,{0}};
    result.vertices[3]=(gp_render_vertex){x0,y1,1,1,0,0,{0}};
    for(unsigned i=0;i<4;i++) {
        for(unsigned c=0;c<3;c++)result.vertices[i].rgba[c]=(uint8_t)(input->rgba[c]*4);
        result.vertices[i].rgba[3]=(uint8_t)input->rgba[3];
    }
    const uint32_t indices[]={0,1,2,0,2,3};memcpy(result.indices,indices,sizeof indices);
    result.vertex_count=4;result.index_count=6;result.alpha_blend=alpha_enabled && input->rgba[3]!=255;
    *out=result;if(error && error_size)error[0]=0;return 1;
}
static void reject(const char *message) {
    fprintf(stderr,"[native-rectangle] %s; refusing legacy graphics fallback\n",message);abort();
}
static uint32_t word(const gp_engine_view *view,uint32_t address) {
    uint8_t b[4];
    if(address>UINT32_MAX-4 || !view->read || !view->read(view->context,address,b,4))reject("Unmapped original rectangle state");
    return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
}
int gp_native_rectangle_entry(uint32_t x,uint32_t y,uint32_t width,uint32_t height,uint32_t stack) {
    gp_engine_view view;if(!gp_native_engine_view(&view))return 0;
    if(stack>UINT32_MAX-20)reject("Invalid original rectangle argument stack");
    uint32_t surface=word(&view,0x53e0b8);if(!surface || surface>UINT32_MAX-16)reject("Invalid original rectangle surface");
    uint32_t viewport_address=word(&view,surface+12);
    if(!viewport_address || viewport_address>UINT32_MAX-32)reject("Invalid original rectangle viewport");
    gp_engine_rect viewport={(int)signed_word(word(&view,viewport_address+8)),(int)signed_word(word(&view,viewport_address+12)),
        (int)signed_word(word(&view,viewport_address+24)),(int)signed_word(word(&view,viewport_address+28))};
    gp_engine_rectangle_input input={.x=x,.y=y,.width=width,.height=height};
    for(unsigned i=0;i<4;i++)input.rgba[i]=word(&view,stack+4+i*4);
    gp_engine_rectangle rectangle;char error[256];
    if(!gp_engine_decode_rectangle(&input,&viewport,word(&view,0x57969c)!=0,word(&view,0x579604)!=0,
                                  &rectangle,error,sizeof error))reject(error);
    if(!rectangle.vertex_count)return 1;
    gp_engine_material_owner *owner=gp_native_material_owner();
    if(owner){
        gp_engine_polygon_events events;
        if(!gp_engine_material_rectangle_49fd04(&owner->state,&owner->current,1,
                word(&view,0x579604),input.rgba[3],&events))
            reject("Unresolved rectangle material transition");
        gp_native_material_commit();
        if(!gp_native_material_draw(0,0,rectangle.vertices,rectangle.vertex_count,
                                    rectangle.indices,rectangle.index_count,1.f,NULL))
            reject(gp_render_error());
        return 1;
    }
    /* Original alpha disable changes render state after raw vertex alpha was
     * packed. Native UI blending reproduces it by submitting alpha255. */
    if(!rectangle.alpha_blend)for(unsigned i=0;i<4;i++)rectangle.vertices[i].rgba[3]=255;
    if(!gp_render_draw(GP_RENDER_UI,0,rectangle.vertices,rectangle.vertex_count,rectangle.indices,rectangle.index_count))reject(gp_render_error());
    return 1;
}
