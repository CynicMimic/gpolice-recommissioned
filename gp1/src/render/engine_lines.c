#include "engine_lines.h"
#include "engine_live_material.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int fail(char *error,size_t size,const char *message){if(size)snprintf(error,size,"%s",message);return 0;}
static int point(int coordinate,int origin,int width) {
    /* ADD word then MOVSX word, followed by original endpoint clamp. The OEM
     * uses width for Y too; retain that source behavior in authentic lines. */
    unsigned low=((uint32_t)coordinate+(uint32_t)origin)&65535;
    int value=low<32768?(int)low:(int)low-65536;
    return value<0?0:value>=width?width-1:value;
}
int gp_engine_decode_line(const gp_engine_line *line,gp_engine_face *out,char *error,size_t size) {
    if(!line||!out||line->width<1||line->width>16384||!isfinite(line->away_offset)||fabsf(line->away_offset)>8)
        return fail(error,size,"Invalid original line domain");
    gp_engine_face face={0};
    int x0=point(line->x0,line->origin_x,line->width),y0=point(line->y0,line->origin_y,line->width);
    int x1=point(line->x1,line->origin_x,line->width),y1=point(line->y1,line->origin_y,line->width);
    face.vertices[0]=(gp_render_vertex){x0,y0,1,1,0,0,{0}};
    face.vertices[1]=(gp_render_vertex){x1,y1,1,1,0,0,{0}};
    face.vertex_count=line->thick?4:2;
    if(line->thick) {
        /* Original495DDF..495E70: offset both endpoint coordinates toward
         * the viewport centre, preserving its unusual quad construction. */
        face.vertices[2]=(gp_render_vertex){x1+(line->centre_x>x1?1:line->away_offset),y1+(line->centre_y>y1?1:line->away_offset),1,1,0,0,{0}};
        face.vertices[3]=(gp_render_vertex){x0+(line->centre_x>x0?1:line->away_offset),y0+(line->centre_y>y0?1:line->away_offset),1,1,0,0,{0}};
        const uint32_t indices[]={0,1,2,0,2,3};memcpy(face.indices,indices,sizeof indices);face.index_count=6;
    }
    for(size_t i=0;i<face.vertex_count;++i)memcpy(face.vertices[i].rgba,line->rgba,4);
    *out=face;if(size)*error=0;return 1;
}
static void reject(const char *message){fprintf(stderr,"[native-line] %s\n",message);abort();}
static uint32_t word(const gp_engine_view *view,uint32_t address) {
    uint8_t b[4];if(!view->read(view->context,address,b,4))reject("Unmapped original line state");
    return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
}
int gp_native_line_entry(uint32_t x0,uint32_t y0,uint32_t x1,uint32_t y1,uint32_t stack,int thick) {
    gp_engine_view view;if(!gp_native_engine_view(&view))return 0;
    if(stack>UINT32_MAX-20)reject("Invalid original line argument stack");
    uint32_t surface=word(&view,0x53e0b8);if(!surface||surface>UINT32_MAX-16)reject("Invalid original line surface");
    uint32_t viewport=word(&view,surface+12);if(!viewport||viewport>UINT32_MAX-16)reject("Invalid original line viewport");
    gp_engine_line line={.x0=(int32_t)x0,.y0=(int32_t)y0,.x1=(int32_t)x1,.y1=(int32_t)y1,
        .origin_x=(int16_t)word(&view,viewport+8),.origin_y=(int16_t)word(&view,viewport+12),
        .width=(int32_t)word(&view,0x588afc),.thick=thick,.away_offset=-1};
    for(unsigned i=0;i<4;++i){uint32_t c=word(&view,stack+4+i*4);if(c>255)reject("Original line colour exceeds RGB8");line.rgba[i]=(uint8_t)c;}
    uint32_t opacity_switch=word(&view,0x579604);
    uint32_t original_alpha=line.rgba[3];
    if(!opacity_switch)line.rgba[3]=255;
    if(thick) {
        line.centre_x=(int32_t)word(&view,0x5429d0);line.centre_y=(int32_t)word(&view,0x5429d4);
        uint32_t bits=word(&view,0x4fd4f0);memcpy(&line.away_offset,&bits,4);
    }
    gp_engine_face face;char error[256];if(!gp_engine_decode_line(&line,&face,error,sizeof error))reject(error);
    gp_engine_material_owner *owner=gp_native_material_owner();
    if(owner){
        gp_engine_polygon_events events;
        if(!gp_engine_material_line_variant(&owner->state,&owner->current,
                thick?0x495ca8:0x495274,opacity_switch,original_alpha,&events))
            reject("Unresolved line material transition");
        gp_native_material_commit();
        int ok=thick?gp_native_material_draw(0,0,face.vertices,face.vertex_count,
                face.indices,face.index_count,1.f,NULL):
                gp_native_material_lines(face.vertices,face.vertex_count);
        if(!ok)reject(gp_render_error());
        return 1;
    }
    int ok=thick?gp_render_draw(GP_RENDER_UI,0,face.vertices,face.vertex_count,face.indices,face.index_count):gp_render_lines(GP_RENDER_UI,face.vertices,face.vertex_count);
    if(!ok)reject(gp_render_error());
    return 1;
}
