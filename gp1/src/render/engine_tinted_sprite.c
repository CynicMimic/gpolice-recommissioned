#include "engine_tinted_sprite.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>
static int fail(char *error,size_t size,const char *message){if(error&&size)snprintf(error,size,"%s",message);return 0;}
int gp_engine_decode_tinted_sprite(const gp_engine_sprite *input,const gp_engine_rect *viewport,
    unsigned tw,unsigned th,uint32_t flags,int opacity,int keyed_alpha,gp_engine_tinted_sprite *out,char *error,size_t size){
    if(!input||!viewport||!out||viewport->width<1||viewport->height<1||viewport->width>16384||viewport->height>16384)
        return fail(error,size,"Invalid original tinted sprite/viewport");
    gp_engine_tinted_sprite result={0};
    int64_t x=input->x,y=input->y,sx=input->source_x,sy=input->source_y;
    int64_t w=input->source_width,h=input->source_height;
    /*49E498..49E505 and49E8D9..49E90B. Empty clipping happens before
     * acquiring/validating the image; clipped-away garbage is not an error. */
    if(x<0){sx-=x;w+=x;x=0;}
    if(y<0){sy-=y;h+=y;y=0;}
    if(x+w>viewport->width)w=viewport->width-x;
    if(y+h>viewport->height)h=viewport->height-y;
    if(w<=0||h<=0){*out=result;if(error&&size)error[0]=0;return 1;}
    if(!tw||!th||tw>4096||th>4096||sx<0||sy<0||sx+w>tw||sy+h>th)
        return fail(error,size,"Visible tinted sprite exceeds its original physical image");
    x+=viewport->x;y+=viewport->y;
    if(x<INT_MIN||y<INT_MIN||x+w>INT_MAX||y+h>INT_MAX)
        return fail(error,size,"Original tinted sprite coordinate overflow");
    const float u0=(float)sx/tw,v0=(float)sy/th,u1=(float)(sx+w)/tw,v1=(float)(sy+h)/th;
    gp_engine_face *face=&result.face;
    face->vertices[0]=(gp_render_vertex){(float)x,(float)y,1,1,u0,v0,{0}};
    face->vertices[1]=(gp_render_vertex){(float)(x+w),(float)y,1,1,u1,v0,{0}};
    face->vertices[2]=(gp_render_vertex){(float)(x+w),(float)(y+h),1,1,u1,v1,{0}};
    face->vertices[3]=(gp_render_vertex){(float)x,(float)(y+h),1,1,u0,v1,{0}};
    for(unsigned i=0;i<4;++i)memcpy(face->vertices[i].rgba,input->rgba,4);
    const uint32_t indices[]={0,1,2,0,2,3};memcpy(face->indices,indices,sizeof indices);
    face->vertex_count=4;face->index_count=6;
    /*Vertex alpha is composed at49E574..49E5CE, before49E91D forces the
     * control value opaque.49E7F9..49E9D0 can then reenable keyed blending. */
    result.blend_enabled=(opacity&&input->rgba[3]!=255)||((flags&1u)&&keyed_alpha);
    result.color_key=!!(flags&1u)&&!keyed_alpha;
    *out=result;if(error&&size)error[0]=0;return 1;
}
