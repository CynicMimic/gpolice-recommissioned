#include "engine_geometry.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>
static int fail(char *error,size_t size,const char *message){if(error&&size)snprintf(error,size,"%s",message);return 0;}
int gp_engine_decode_sprite(const gp_engine_sprite *input,const gp_engine_rect *viewport,unsigned tw,unsigned th,gp_engine_face *out,char *error,size_t size){
    if(!input || !viewport || !out || !tw || !th || tw>4096 || th>4096 || viewport->width<1 || viewport->height<1 || viewport->width>16384 || viewport->height>16384)return fail(error,size,"Invalid native sprite image/viewport");
    gp_engine_face face={0};gp_engine_sprite s=*input;
    if(s.width<=0 || s.height<=0){*out=face;if(error&&size)error[0]=0;return 1;}
    if(s.source_x<0 || s.source_y<0 || s.source_width<=0 || s.source_height<=0 || (int64_t)s.source_x+s.source_width>tw || (int64_t)s.source_y+s.source_height>th || s.width>65535 || s.height>65535 || s.x< -65535 || s.y< -65535 || s.x>65535 || s.y>65535)return fail(error,size,"Unsupported native source sprite rectangle");
    /* Preserve original integer truncation and its left, top, right, bottom
     * clipping order. Wide products avoid original int32 intermediate overflow. */
    if(s.x<0){int clip=(int)((int64_t)s.source_width*s.x/s.width);s.source_x-=clip;s.source_width+=clip;s.width+=s.x;s.x=0;}
    if(s.y<0){int clip=(int)((int64_t)s.source_height*s.y/s.height);s.source_y-=clip;s.source_height+=clip;s.height+=s.y;s.y=0;}
    if(s.width<=0 || s.height<=0 || s.x>=viewport->width || s.y>=viewport->height){*out=face;if(error&&size)error[0]=0;return 1;}
    if((int64_t)s.x+s.width>viewport->width){int visible=viewport->width-s.x;s.source_width=(int)((int64_t)s.source_width*visible/s.width);s.width=visible;}
    if((int64_t)s.y+s.height>viewport->height){int visible=viewport->height-s.y;s.source_height=(int)((int64_t)s.source_height*visible/s.height);s.height=visible;}
    int64_t x=(int64_t)s.x+viewport->x,y=(int64_t)s.y+viewport->y;
    if(x<INT_MIN || x+s.width>INT_MAX || y<INT_MIN || y+s.height>INT_MAX)return fail(error,size,"Native sprite coordinate overflow");
    float u=(float)s.source_x/tw,v=(float)s.source_y/th,ur=(float)(s.source_x+s.source_width)/tw,vb=(float)(s.source_y+s.source_height)/th;
    face.vertices[0]=(gp_render_vertex){(float)x,(float)y,0,1,u,v,{0}};
    face.vertices[1]=(gp_render_vertex){(float)(x+s.width),(float)y,0,1,ur,v,{0}};
    face.vertices[2]=(gp_render_vertex){(float)(x+s.width),(float)(y+s.height),0,1,ur,vb,{0}};
    face.vertices[3]=(gp_render_vertex){(float)x,(float)(y+s.height),0,1,u,vb,{0}};
    for(unsigned i=0;i<4;i++)memcpy(face.vertices[i].rgba,s.rgba,4);
    const uint32_t indices[]={0,1,2,0,2,3};memcpy(face.indices,indices,sizeof indices);face.vertex_count=4;face.index_count=6;
    *out=face;if(error&&size)error[0]=0;return 1;
}
int gp_engine_decode_flagged_sprite(const gp_engine_sprite *input,const gp_engine_rect *viewport,unsigned tw,unsigned th,uint32_t flags,int alpha_enabled,gp_engine_face *out,char *error,size_t size){
    return gp_engine_decode_flagged_texture_sprite(input,viewport,tw,th,0,flags,alpha_enabled,out,error,size);
}
int gp_engine_decode_flagged_texture_sprite(const gp_engine_sprite *input,const gp_engine_rect *viewport,unsigned tw,unsigned th,
                                   uint32_t texture_flags,uint32_t flags,int alpha_enabled,gp_engine_face *out,char *error,size_t size){
    if(!input || !viewport || !out || viewport->width<1 || viewport->height<1 || viewport->width>16384 || viewport->height>16384)
        return fail(error,size,"Invalid original flagged sprite descriptor/viewport");
    gp_engine_sprite sprite=*input;gp_engine_face clipped={0};
    /*49C7A7..49C80A clips the unscaled destination before leasing its texture.
     * Offscreen sprites can therefore be discarded before source validation.
     * Use wide temporaries so malformed coordinates never overflow host C. */
    int64_t x=sprite.x,y=sprite.y,sx=sprite.source_x,sy=sprite.source_y;
    int64_t width=sprite.source_width,height=sprite.source_height;
    if(x<0){sx-=x;width+=x;x=0;}
    if(y<0){sy-=y;height+=y;y=0;}
    if(x+width>viewport->width)width=viewport->width-x;
    if(y+height>viewport->height)height=viewport->height-y;
    if(width<=0 || height<=0){*out=clipped;if(error&&size)error[0]=0;return 1;}
    if(input->source_x<0 || input->source_y<0 || sx>INT_MAX || sy>INT_MAX || width>65535 || height>65535 || x>65535 || y>65535)
        return fail(error,size,"Unsupported original flagged sprite source rectangle");
    sprite.x=(int)x;sprite.y=(int)y;sprite.source_x=(int)sx;sprite.source_y=(int)sy;
    sprite.width=sprite.source_width=(int)width;sprite.height=sprite.source_height=(int)height;
    memset(sprite.rgba,255,sizeof sprite.rgba);sprite.rgba[3]=(flags&1u)&&alpha_enabled?128:255;
    /* Original descriptor bit1 describes storage transposition. The resource
     * cache retains its physical image; compose the original turn/flip change
     * and validate source bounds against the corresponding logical axes. */
    if(texture_flags&2u) {
        unsigned swap=tw;tw=th;th=swap;
        if(!(flags&0x118u))flags|=8u;
        else if(flags&8u)flags^=0x18u;
        else if(flags&16u)flags^=0x110u;
        else if(flags&256u)flags^=256u;
        flags^=4u;
    }
    if(!gp_engine_decode_sprite(&sprite,viewport,tw,th,&clipped,error,size))return 0;
    if(!clipped.vertex_count){*out=clipped;return 1;}
    /* Original branch precedence is bit3, bit4, bit8. Other bits are ignored.
     * Clipping happens before orientation, including source-coordinate cuts. */
    unsigned turn=(flags&8u)?1u:(flags&16u)?2u:(flags&256u)?3u:0u;
    float u0=clipped.vertices[0].u,u1=clipped.vertices[2].u;
    float v0=clipped.vertices[0].v,v1=clipped.vertices[2].v;
    if(turn&1u){float swap=u0;u0=v0;v0=swap;swap=u1;u1=v1;v1=swap;}
    if(flags&2u){float swap=u0;u0=u1;u1=swap;}
    if(flags&4u){float swap=v0;v0=v1;v1=swap;}
    gp_engine_face face=clipped;
    for(unsigned i=0;i<4;i++){
        face.vertices[i]=clipped.vertices[(i+turn)&3u];
        face.vertices[i].u=(i==1||i==2)?u1:u0;
        face.vertices[i].v=i>=2?v1:v0;
        face.vertices[i].depth=1;
    }
    *out=face;return 1;
}
