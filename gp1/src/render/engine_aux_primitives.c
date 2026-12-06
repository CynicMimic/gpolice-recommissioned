/* Original untextured UI quads, reconstructed from engine arguments. */
#include "engine_aux_primitives.h"
#include "engine_live_material.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(char *error,size_t size,const char *message){if(error&&size)snprintf(error,size,"%s",message);return 0;}
static int64_t signed32(uint32_t value){return value<=INT32_MAX?(int64_t)value:(int64_t)value-INT64_C(4294967296);}
static int32_t signed16(uint32_t value){value&=65535;return value<=32767?(int32_t)value:(int32_t)value-65536;}
static void colour(gp_render_vertex *v,uint32_t packed){
    v->rgba[0]=(uint8_t)(packed>>16);v->rgba[1]=(uint8_t)(packed>>8);
    v->rgba[2]=(uint8_t)packed;v->rgba[3]=(uint8_t)(packed>>24);
}
int gp_engine_decode_aux(const gp_engine_aux_input *input,const gp_engine_rect *viewport,
                         int extend_endpoints,int alpha_enabled,gp_engine_aux_primitive *out,
                         char *error,size_t error_size){
    if(!input||!viewport||!out)return fail(error,error_size,"Missing auxiliary primitive source arguments");
    gp_engine_aux_primitive result={0};
    for(unsigned i=0;i<4;i++){result.vertices[i].depth=1;result.vertices[i].reciprocal_w=1;}
    if(input->entry==0x49efc8){
        for(unsigned i=0;i<4;i++){
            /* Original adds signed16 to the32-bit origin, then FILDs a qword
             * with a zero high half. Negative wrapped sums stay unsigned. */
            uint32_t x=(uint32_t)signed16(input->points[i])+(uint32_t)viewport->x;
            uint32_t y=(uint32_t)signed16(input->points[i]>>16)+(uint32_t)viewport->y;
            result.vertices[i].x=(float)x;result.vertices[i].y=(float)y;
        }
        /* Preserve the original one-corner green/alpha ramp. Argument1 is
         * unused, and the other three vertex colours really are zero. */
        colour(&result.vertices[0],(input->arguments[0]<<8)|(input->arguments[2]<<24));
        result.alpha_blend=alpha_enabled&&input->arguments[2]!=255;
    }else if(input->entry==0x4a00cc){
        if(viewport->width<1||viewport->height<1||viewport->width>16384||viewport->height>16384)
            return fail(error,error_size,"Invalid original gradient viewport");
        uint32_t x=input->x,y=input->y,width=input->width,height=input->height;
        if(signed32(x)<0){width+=x;x=0;}
        if(signed32(y)<0){height+=y;y=0;}
        /* Unlike49FD04, this gradient clips to width/height without+1. */
        if(signed32(x+width)>viewport->width)width=(uint32_t)viewport->width-x;
        if(signed32(y+height)>viewport->height)height=(uint32_t)viewport->height-y;
        if(signed32(width)<=0||signed32(height)<=0){*out=(gp_engine_aux_primitive){0};if(error&&error_size)*error=0;return 1;}
        for(unsigned i=0;i<6;i++)if(input->arguments[i]>63)return fail(error,error_size,"Original gradient colour exceeds RGB6");
        if(input->arguments[7]>255)return fail(error,error_size,"Original gradient opacity exceeds alpha8");
        if(extend_endpoints){++width;++height;}
        x+=(uint32_t)viewport->x;y+=(uint32_t)viewport->y;
        uint32_t right=x+width-1,bottom=y+height-1;
        const uint32_t xy[4][2]={{x,y},{right,y},{right,bottom},{x,bottom}};
        for(unsigned i=0;i<4;i++){
            result.vertices[i].x=(float)signed32(xy[i][0]);result.vertices[i].y=(float)signed32(xy[i][1]);
            unsigned second=input->arguments[6]?(i==1||i==2):(i>=2),offset=second?3:0;
            colour(&result.vertices[i],(input->arguments[7]<<24)|(input->arguments[offset]<<18)|
                   (input->arguments[offset+1]<<10)|(input->arguments[offset+2]<<2));
        }
        result.alpha_blend=alpha_enabled&&input->arguments[7]!=255;
    }else return fail(error,error_size,"Unsupported auxiliary primitive entry");
    const uint32_t indices[6]={0,1,2,0,2,3};memcpy(result.indices,indices,sizeof indices);
    result.vertex_count=4;result.index_count=6;*out=result;if(error&&error_size)*error=0;return 1;
}
static void reject(const char *message){fprintf(stderr,"[native-aux-primitive] %s; refusing legacy graphics fallback\n",message);abort();}
static uint32_t word(const gp_engine_view *view,uint32_t address){
    uint8_t bytes[4];if(address>UINT32_MAX-3||!view->read||!view->read(view->context,address,bytes,4))reject("Unmapped original auxiliary primitive data");
    return (uint32_t)bytes[0]|(uint32_t)bytes[1]<<8|(uint32_t)bytes[2]<<16|(uint32_t)bytes[3]<<24;
}
int gp_native_aux_primitive_entry(uint32_t entry,uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t stack){
    gp_engine_view view;if(!gp_native_engine_view(&view))return 0;
    unsigned arguments=entry==0x49efc8?3:entry==0x4a00cc?8:0;
    if(!arguments)reject("Unimplemented auxiliary primitive entry");
    if(stack>UINT32_MAX-arguments*4-4)reject("Invalid auxiliary primitive stack");
    uint32_t surface=word(&view,0x53e0b8);
    if(!surface||surface>UINT32_MAX-16)reject("Invalid auxiliary primitive surface");
    uint32_t rectangle=word(&view,surface+12);
    if(!rectangle||rectangle>UINT32_MAX-32)reject("Invalid auxiliary primitive viewport");
    gp_engine_rect viewport={(int)signed32(word(&view,rectangle+8)),(int)signed32(word(&view,rectangle+12)),0,0};
    gp_engine_aux_input input={.entry=entry,.x=a,.y=b,.width=c,.height=d};
    if(entry==0x49efc8){
        const uint32_t addresses[]={a,b,c,d};for(unsigned i=0;i<4;i++)input.points[i]=word(&view,addresses[i]);
        input.arguments[0]=word(&view,stack+4);input.arguments[2]=word(&view,stack+12);
    }else{
        viewport.width=(int)signed32(word(&view,rectangle+24));viewport.height=(int)signed32(word(&view,rectangle+28));
        for(unsigned i=0;i<arguments;i++)input.arguments[i]=word(&view,stack+4+i*4);
    }
    gp_engine_aux_primitive primitive;char error[256];
    if(!gp_engine_decode_aux(&input,&viewport,entry==0x4a00cc&&word(&view,0x57969c)!=0,
                            word(&view,0x579604)!=0,&primitive,error,sizeof error))reject(error);
    if(!primitive.vertex_count)return 1;
    gp_engine_material_owner *owner=gp_native_material_owner();
    if(owner){
        gp_engine_polygon_events events;
        uint32_t alpha_argument=entry==0x49efc8?input.arguments[2]:input.arguments[7];
        if(!gp_engine_material_aux_variant(&owner->state,&owner->current,entry,1,
                word(&view,0x579604),alpha_argument,&events))
            reject("Unresolved auxiliary material transition");
        gp_native_material_commit();
        if(!gp_native_material_draw(0,0,primitive.vertices,primitive.vertex_count,
                                    primitive.indices,primitive.index_count,1.f,NULL))
            reject(gp_render_error());
        return 1;
    }
    if(!primitive.alpha_blend)for(unsigned i=0;i<4;i++)primitive.vertices[i].rgba[3]=255;
    if(!gp_render_draw(GP_RENDER_UI,0,primitive.vertices,primitive.vertex_count,primitive.indices,primitive.index_count))reject(gp_render_error());
    return 1;
}
