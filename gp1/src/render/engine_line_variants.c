#include "engine_line_variants.h"
#include "engine_live_material.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(char *error,size_t size,const char *message) {
    if(error && size)snprintf(error,size,"%s",message);
    return 0;
}
static int read_bytes(const gp_engine_view *v,uint32_t address,void *out,size_t size) {
    return size<=UINT32_MAX && address<=UINT32_MAX-size && v->read(v->context,address,out,size);
}
static int word(const gp_engine_view *v,uint32_t address,uint32_t *out) {
    uint8_t bytes[4];
    if(!read_bytes(v,address,bytes,4))return 0;
    *out=(uint32_t)bytes[0]|(uint32_t)bytes[1]<<8|(uint32_t)bytes[2]<<16|(uint32_t)bytes[3]<<24;
    return 1;
}
static int wrap16(uint32_t value,uint32_t offset) {
    unsigned low=(value+offset)&65535;
    return low<32768?(int)low:(int)low-65536;
}
static int clamp(int coordinate,int limit) {
    return coordinate<0?0:coordinate>=limit?limit-1:coordinate;
}
int gp_engine_decode_line_variant(const gp_engine_view *view,const gp_engine_line_variant_input *input,
                         gp_engine_line_variant *out,char *error,size_t error_size) {
    if(!view || !view->read || !input || !out)return fail(error,error_size,"Invalid native line arguments");
    unsigned variant;
    switch(input->entry) {
    case 0x495020:variant=0;break;
    case 0x495568:variant=2;break;case 0x4958a0:variant=3;break;
    case 0x4960bc:variant=5;break;
    default:return fail(error,error_size,"Unknown original line entry");
    }
    unsigned colour=variant%3;
    size_t arguments=colour==0?2:colour==1?4:7;
    if(input->argument_count!=arguments)return fail(error,error_size,"Wrong original line argument count");
    uint32_t surface,viewport,offset_x,offset_y;
    if(!word(view,0x53e0b8,&surface) || !surface || surface>UINT32_MAX-16 ||
       !word(view,surface+12,&viewport) || !viewport || viewport>UINT32_MAX-16 ||
       !word(view,viewport+8,&offset_x) || !word(view,viewport+12,&offset_y))
        return fail(error,error_size,"Unmapped original line viewport");
    int x0=wrap16(input->x0,offset_x),y0=wrap16(input->y0,offset_y);
    int x1=wrap16(input->x1,offset_x),y1=wrap16(input->y1,offset_y);
    /* The indexed true-line entry has no software clamp. The other five
     * deliberately use the same original limit for both axes. */
    if(variant) {
        uint32_t limit;
        if(!word(view,0x588afc,&limit) || limit<1 || limit>32768)
            return fail(error,error_size,"Invalid original line coordinate limit");
        x0=clamp(x0,(int)limit);y0=clamp(y0,(int)limit);
        x1=clamp(x1,(int)limit);y1=clamp(y1,(int)limit);
    }
    gp_engine_line_variant line={0};uint8_t colours[2][4]={{0}};
    if(!colour) {
        uint32_t index=input->arguments[0]&255;
        uint8_t palette[3];
        if(view->palette>UINT32_MAX-768 || !read_bytes(view,view->palette+index*3,palette,3))
            return fail(error,error_size,"Unmapped original line palette");
        for(unsigned i=0;i<3;i++) {
            if(palette[i]>63)return fail(error,error_size,"Original line palette exceeds RGB6");
            colours[0][i]=(uint8_t)(palette[i]*4);
        }
        colours[0][3]=255;memcpy(colours[1],colours[0],4);
        int64_t ax=(int64_t)view->origin_x+x0,ay=(int64_t)view->origin_y-y0;
        int64_t bx=(int64_t)view->origin_x+x1,by=(int64_t)view->origin_y-y1;
        if(ax<INT_MIN || ax>INT_MAX || ay<INT_MIN || ay>INT_MAX ||
           bx<INT_MIN || bx>INT_MAX || by<INT_MIN || by>INT_MAX)
            return fail(error,error_size,"Original indexed line coordinate overflow");
        x0=(int)ax;y0=(int)ay;x1=(int)bx;y1=(int)by;
    } else {
        for(size_t i=0;i<arguments;i++)if(input->arguments[i]>255)
            return fail(error,error_size,"Original line colour exceeds RGBA8");
        for(unsigned i=0;i<3;i++) {
            colours[0][i]=(uint8_t)input->arguments[i];
            colours[1][i]=(uint8_t)input->arguments[colour==2?i+3:i];
        }
        colours[0][3]=colours[1][3]=(uint8_t)input->arguments[colour==2?6:3];
        uint32_t alpha_enabled;
        if(!word(view,0x579604,&alpha_enabled))return fail(error,error_size,"Unmapped original line opacity state");
        line.alpha_blend=alpha_enabled && colours[0][3]!=255;
    }
    line.vertices[0]=(gp_render_vertex){(float)x0,(float)y0,1,1,0,0,{0}};
    line.vertices[1]=(gp_render_vertex){(float)x1,(float)y1,1,1,0,0,{0}};
    memcpy(line.vertices[0].rgba,colours[0],4);memcpy(line.vertices[1].rgba,colours[1],4);
    if(variant>=3) {
        line.triangles=1;line.vertex_count=4;line.index_count=6;
        line.vertices[2]=line.vertices[1];line.vertices[3]=line.vertices[0];
        for(unsigned i=2;i<4;i++) {
            /* Original fallback expands each endpoint one pixel toward the
             * original screen center, with equality selecting minus one. */
            line.vertices[i].x+=view->origin_x>line.vertices[i].x?1.f:-1.f;
            line.vertices[i].y+=view->origin_y>line.vertices[i].y?1.f:-1.f;
        }
        const uint32_t indices[]={0,1,2,0,2,3};memcpy(line.indices,indices,sizeof indices);
    } else {
        line.vertex_count=2;line.index_count=2;line.indices[0]=0;line.indices[1]=1;
    }
    *out=line;if(error && error_size)error[0]=0;return 1;
}
static void reject(const char *message) {
    fprintf(stderr,"[native-line] %s; refusing legacy graphics fallback\n",message);abort();
}
int gp_native_line_variant_entry(uint32_t entry,uint32_t x0,uint32_t y0,
                                uint32_t x1,uint32_t y1,uint32_t stack) {
    gp_engine_view view;if(!gp_native_engine_view(&view))return 0;
    size_t arguments;
    if(entry==0x495020 || entry==0x4958a0)arguments=2;
    else if(entry==0x495568 || entry==0x4960bc)arguments=7;
    else {reject("Unknown original line variant");return 0;}
    if(arguments==2 || entry==0x4960bc) {
        uint32_t x,y;
        if(!word(&view,0x5429d0,&x) || !word(&view,0x5429d4,&y))
            reject("Unmapped original line screen center");
        view.origin_x=(int32_t)x;view.origin_y=(int32_t)y;
    }
    if(arguments==2)view.palette=0x5419cc;
    if(stack>UINT32_MAX-4-arguments*4)reject("Invalid original line argument stack");
    gp_engine_line_variant_input input={.entry=entry,.x0=x0,.y0=y0,.x1=x1,.y1=y1,.argument_count=arguments};
    for(size_t i=0;i<arguments;i++)if(!word(&view,stack+4+(uint32_t)i*4,&input.arguments[i]))
        reject("Unmapped original line arguments");
    gp_engine_line_variant line;char message[256];
    if(!gp_engine_decode_line_variant(&view,&input,&line,message,sizeof message))reject(message);
    gp_engine_material_owner *owner=gp_native_material_owner();
    if(owner){
        uint32_t opacity_switch;
        gp_engine_polygon_events events;
        if(!word(&view,0x579604,&opacity_switch))reject("Unmapped line opacity switch");
        if(!gp_engine_material_line_variant(&owner->state,&owner->current,entry,
                opacity_switch,arguments==2?255:input.arguments[6],&events))
            reject("Unresolved line material transition");
        gp_native_material_commit();
        int ok=line.triangles?gp_native_material_draw(0,0,line.vertices,line.vertex_count,
                line.indices,line.index_count,1.f,NULL):
                gp_native_material_lines(line.vertices,line.vertex_count);
        if(!ok)reject(gp_render_error());
        return 1;
    }
    /* The renderer UI class blends; alpha255 reproduces the original disabled
     * alpha state without changing the pure decoder's original vertex data. */
    if(!line.alpha_blend)for(size_t i=0;i<line.vertex_count;i++)line.vertices[i].rgba[3]=255;
    int ok=line.triangles?gp_render_draw(GP_RENDER_UI,0,line.vertices,line.vertex_count,line.indices,line.index_count):
        gp_render_lines(GP_RENDER_UI,line.vertices,line.vertex_count);
    if(!ok)reject(gp_render_error());
    return 1;
}
