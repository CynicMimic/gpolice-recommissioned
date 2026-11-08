#include "engine_quad_family.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int fail(char *error,size_t size,const char *message){
    if(error&&size)snprintf(error,size,"%s",message);
    return 0;
}

int gp_engine_decode_direct_quad(const gp_engine_direct_quad *input,
                                 const gp_engine_rect *viewport,
                                 unsigned tw,unsigned th,uint32_t flags,
                                 int opacity,int keyed_alpha,
                                 gp_engine_quad_result *out,char *error,size_t size){
    if(!input||!viewport||!out||!tw||!th||tw>4096||th>4096)
        return fail(error,size,"Invalid original direct quad or physical image");
    /* 49C2D4 has no viewport clipping branch. It writes four positions and
     * source UVs even when the destination is outside the current viewport. */
    int64_t sx=input->source_x,sy=input->source_y,w=input->width,h=input->height;
    int64_t x=(int64_t)input->x+viewport->x,y=(int64_t)input->y+viewport->y;
    if(w<=0||h<=0||sx<0||sy<0||sx+w>tw||sy+h>th||
       x<INT_MIN||y<INT_MIN||x+w>INT_MAX||y+h>INT_MAX)
        return fail(error,size,"Original direct quad exceeds image or coordinate range");
    gp_engine_quad_result result={0};
    gp_engine_face *face=&result.face;
    float u0=(float)sx/tw,v0=(float)sy/th;
    float u1=(float)(sx+w)/tw,v1=(float)(sy+h)/th;
    face->vertices[0]=(gp_render_vertex){(float)x,(float)y,1,1,u0,v0,{255,255,255,input->alpha}};
    face->vertices[1]=(gp_render_vertex){(float)(x+w),(float)y,1,1,u1,v0,{255,255,255,input->alpha}};
    face->vertices[2]=(gp_render_vertex){(float)(x+w),(float)(y+h),1,1,u1,v1,{255,255,255,input->alpha}};
    face->vertices[3]=(gp_render_vertex){(float)x,(float)(y+h),1,1,u0,v1,{255,255,255,input->alpha}};
    const uint32_t indices[]={0,1,2,0,2,3};
    memcpy(face->indices,indices,sizeof indices);face->vertex_count=4;face->index_count=6;
    /* 49C565..49C5D5 uses the caller alpha only when general opacity is on.
     * Keyed images can subsequently enable alpha blending independently. */
    result.blend_enabled=(opacity&&input->alpha!=255)||((flags&1u)&&keyed_alpha);
    result.color_key=!!(flags&1u)&&!keyed_alpha;
    *out=result;if(error&&size)error[0]=0;return 1;
}
int gp_engine_decode_scaled_quad(uint32_t entry,const gp_engine_scaled_quad *input,
                                 const gp_engine_rect *viewport,
                                 unsigned tw,unsigned th,uint32_t texture_flags,
                                 int opacity,int keyed_alpha,
                                 gp_engine_quad_result *out,char *error,size_t size){
    if((entry!=0x49d0b4u&&entry!=0x49da44u)||!input||!viewport||!out)
        return fail(error,size,"Invalid original scaled quad entry or arguments");
    gp_engine_sprite sprite={.source_x=input->source_x,.source_y=input->source_y,
        .source_width=input->source_width,.source_height=input->source_height,
        .x=input->x,.y=input->y,.width=input->width,.height=input->height,
        .rgba={255,255,255,255}};
    uint32_t flags=input->orientation;
    if(texture_flags&2u){
        unsigned swap=tw;tw=th;th=swap;
        if(!(flags&0x118u))flags|=8u;
        else if(flags&8u)flags^=0x18u;
        else if(flags&16u)flags^=0x110u;
        else if(flags&256u)flags^=256u;
        flags^=4u;
    }
    /* 49D15A/49D162 (and 49DB56/49DB5E) exit before image geometry or
     * material when a nonnegative destination has zero visible extent. Live
     * HUD calls can pair a zero source height with zero destination height. */
    if((sprite.width==0||sprite.height==0)&&sprite.x>=0&&sprite.y>=0&&
       tw&&th&&tw<=4096&&th<=4096&&viewport->width>0&&viewport->height>0){
        *out=(gp_engine_quad_result){0};if(error&&size)error[0]=0;return 1;
    }
    /* OEM 49D0B4/49DA44 clip left, top, right, bottom in that order. Both
     * bottom branches multiply the visible destination height by EBP, the
     * current source WIDTH (49D12C / 49DB28), not source height. This is a
     * deterministic OEM quirk: the stack slot read later is the source-height
     * caller argument, not an uninitialized local. */
    if(!tw||!th||tw>4096||th>4096||viewport->width<1||viewport->height<1||
       viewport->width>16384||viewport->height>16384||
       sprite.source_x< -65535||sprite.source_x>65535||
       sprite.source_y< -65535||sprite.source_y>65535||
       sprite.source_width<=0||sprite.source_width>32767||
       sprite.source_height<=0||sprite.source_height>32767||
       sprite.width>65535||sprite.height>65535||
       sprite.x< -65535||sprite.y< -65535||sprite.x>65535||sprite.y>65535)
        return fail(error,size,"Unsupported original scaled quad source rectangle");
    /* These are texture coordinates, not CPU image reads. OEM scaled calls
     * can extend outside the image (live 128x128 source 0,-4,127,131).
     * Preserve their UVs through clipping/orientation; the owned GPU texture
     * retains its existing edge-clamp sampler. Bound arithmetic independently
     * of texture dimensions rather than rejecting valid signed coordinates. */
    if(sprite.x<0&&sprite.width>0){int cut=(int)((int64_t)sprite.source_width*sprite.x/sprite.width);
        sprite.source_x-=cut;sprite.source_width+=cut;sprite.width+=sprite.x;sprite.x=0;}
    if(sprite.y<0&&sprite.height>0){int cut=(int)((int64_t)sprite.source_height*sprite.y/sprite.height);
        sprite.source_y-=cut;sprite.source_height+=cut;sprite.height+=sprite.y;sprite.y=0;}
    if(sprite.width>0&&sprite.height>0&&sprite.x<viewport->width&&sprite.y<viewport->height){
        if((int64_t)sprite.x+sprite.width>viewport->width){int visible=viewport->width-sprite.x;
            sprite.source_width=(int)((int64_t)sprite.source_width*visible/sprite.width);sprite.width=visible;}
        if((int64_t)sprite.y+sprite.height>viewport->height){int visible=viewport->height-sprite.y;
            sprite.source_height=(int)((int64_t)sprite.source_width*visible/sprite.height);sprite.height=visible;}
    }
    gp_engine_face clipped={0};
    if(sprite.width>0&&sprite.height>0&&sprite.x<viewport->width&&sprite.y<viewport->height){
        int64_t x=(int64_t)sprite.x+viewport->x,y=(int64_t)sprite.y+viewport->y;
        if(x<INT_MIN||x+sprite.width>INT_MAX||y<INT_MIN||y+sprite.height>INT_MAX)
            return fail(error,size,"Original scaled quad coordinate overflow");
        float u0=(float)sprite.source_x/tw,u1=(float)(sprite.source_x+sprite.source_width)/tw;
        float v0=(float)sprite.source_y/th,v1=(float)(sprite.source_y+sprite.source_height)/th;
        clipped.vertices[0]=(gp_render_vertex){(float)x,(float)y,0,1,u0,v0,{0}};
        clipped.vertices[1]=(gp_render_vertex){(float)(x+sprite.width),(float)y,0,1,u1,v0,{0}};
        clipped.vertices[2]=(gp_render_vertex){(float)(x+sprite.width),(float)(y+sprite.height),0,1,u1,v1,{0}};
        clipped.vertices[3]=(gp_render_vertex){(float)x,(float)(y+sprite.height),0,1,u0,v1,{0}};
        const uint32_t indices[]={0,1,2,0,2,3};
        memcpy(clipped.indices,indices,sizeof indices);clipped.vertex_count=4;clipped.index_count=6;
    }
    gp_engine_quad_result result={0};
    if(!clipped.vertex_count){*out=result;if(error&&size)error[0]=0;return 1;}
    unsigned turn=(flags&8u)?1u:(flags&16u)?2u:(flags&256u)?3u:0u;
    float u0=clipped.vertices[0].u,u1=clipped.vertices[2].u;
    float v0=clipped.vertices[0].v,v1=clipped.vertices[2].v;
    if(turn&1u){float swap=u0;u0=v0;v0=swap;swap=u1;u1=v1;v1=swap;}
    if(flags&2u){float swap=u0;u0=u1;u1=swap;}
    if(flags&4u){float swap=v0;v0=v1;v1=swap;}
    result.face=clipped;
    for(unsigned i=0;i<4;++i){
        gp_render_vertex *vertex=&result.face.vertices[i];
        *vertex=clipped.vertices[(i+turn)&3u];
        vertex->u=(i==1||i==2)?u1:u0;
        vertex->v=i>=2?v1:v0;
        vertex->depth=1;
        uint32_t rgb=0xffffffu;
        if(entry==0x49da44u){
            uint32_t packed=i<2?input->top_rgb:input->bottom_rgb;
            rgb=(packed<<16)|(packed<<8)|packed;
        }
        vertex->rgba[0]=(uint8_t)(rgb>>16);vertex->rgba[1]=(uint8_t)(rgb>>8);
        vertex->rgba[2]=(uint8_t)rgb;
        vertex->rgba[3]=entry==0x49da44u?255:(input->orientation&1u)?128:255;
    }
    unsigned working_alpha=(input->orientation&1u)?128:255;
    result.blend_enabled=(opacity&&working_alpha!=255)||((texture_flags&1u)&&keyed_alpha);
    result.color_key=!!(texture_flags&1u)&&!keyed_alpha;
    *out=result;if(error&&size)error[0]=0;return 1;
}
