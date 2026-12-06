/* Mutable projected object fields must be read after frame begin. */
#include "engine_geometry.h"
#include "engine_texture.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
void gp_native_shadow_live_frame_begin(int game_phase){(void)game_phase;}
void gp_native_shadow_live_frame_end(void){}
static uint8_t memory[0x640000];static gp_engine_face drawn;static unsigned draws,reads;
static void word(uint32_t a,uint32_t v){assert(a<=sizeof memory-4);for(unsigned i=0;i<4;++i)memory[a+i]=(uint8_t)(v>>(i*8));}
static int reader(void *context,uint32_t a,void *p,size_t n){(void)context;if(a>sizeof memory||n>sizeof memory-a)return 0;++reads;memcpy(p,memory+a,n);return 1;}
int gp_render_begin(gp_render_phase p,int w,int h,const float rgb[3]){(void)p;(void)rgb;assert(w==80&&h==60);return 1;}
int gp_render_end(void){return 1;}
gp_render_part_span gp_render_part_open(void){gp_render_part_span s={0,0};return s;}
void gp_render_part_close(gp_render_part part,gp_render_part_span span){(void)part;(void)span;}
int gp_render_get_info(gp_render_info *p){(void)p;abort();}
const char *gp_render_error(void){return "Unexpected renderer failure";}
int gp_render_draw(gp_render_class kind,uint32_t texture,const gp_render_vertex *v,size_t n,const uint32_t *i,size_t ni){
    assert(kind==GP_RENDER_OPAQUE||kind==GP_RENDER_BLEND);assert(texture==0||texture==77);assert(n==3&&ni==3);++draws;
    memcpy(drawn.vertices,v,n*sizeof *v);memcpy(drawn.indices,i,ni*sizeof *i);drawn.vertex_count=n;drawn.index_count=ni;return 1;
}
int gp_render_draw_fog(gp_render_class kind,uint32_t t,const gp_render_vertex *v,size_t n,const uint32_t *i,size_t ni,float visibility,const uint8_t rgb[3]){(void)rgb;assert(visibility==1);return gp_render_draw(kind,t,v,n,i,ni);}
int gp_engine_texture_register(gp_engine_textures *t,uint32_t h,int n,char *e,size_t z){(void)t;(void)h;(void)n;(void)e;(void)z;abort();}
int gp_engine_texture_stage(gp_engine_textures*t,uint32_t h,int n,int*c,char*e,size_t z){(void)t;(void)h;(void)n;(void)c;(void)e;(void)z;abort();}
int gp_engine_texture_metadata(const gp_engine_textures*t,uint32_t h,gp_engine_texture*out){assert(t==(void *)(uintptr_t)1&&h==0x1234);*out=(gp_engine_texture){77,32,16,0,1};return 1;}
int gp_engine_texture_ensure(gp_engine_textures*t,uint32_t h,char*e,size_t z){(void)e;(void)z;assert(t==(void *)(uintptr_t)1&&h==0x1234);return 1;}
int gp_engine_texture_find_handle(const gp_engine_textures *cache,uint32_t handle,gp_engine_texture *out){assert(cache==(void *)(uintptr_t)1&&handle==0x1234);*out=(gp_engine_texture){77,32,16,0,1};return 1;}
static void verify(int x,int y,int maxx,int maxy,int depth){
    assert(drawn.vertices[0].x==x&&drawn.vertices[0].y==y);
    assert(drawn.vertices[1].x==maxx&&drawn.vertices[2].y==maxy);
    float d=(float)(1000.0/999.0*(1.0-1.0/depth));
    for(unsigned i=0;i<3;i++){assert(fabsf(drawn.vertices[i].depth-d)<1e-7f);assert(drawn.vertices[i].reciprocal_w==1.f/depth);}
}
int main(void){
    gp_engine_view view={reader,NULL,0x5419cc,80,60,-99,-99,-50,1,1000};const float black[]={0,0,0};
    assert(!gp_native_engine_flat_face(0)&&!gp_native_engine_textured_face(0,0,0)&&!reads);
    assert(gp_native_engine_textures((void *)(uintptr_t)1));assert(gp_native_engine_begin(&view,black));
    word(0x600000,0x610000);memory[0x600004]=1;
    memory[view.palette+3]=63;memory[view.palette+4]=32;memory[view.palette+5]=17;
    const int16_t xy[3][2]={{10,-10},{200,-10},{10,-200}};
    for(unsigned i=0;i<3;i++){
        uint32_t edge=0x610000+i*24,a=0x620000+i*32,b=0x620000+((i+1)%3)*32;
        word(edge,i<2?edge+24:0);word(edge+4,a);word(edge+8,b);
        word(edge+12,0x630000+i*8);word(edge+16,0x630000+((i+1)%3)*8);
        word(a,(uint16_t)xy[i][0]|(uint32_t)(uint16_t)xy[i][1]<<16);word(a+0x1a,83u<<16);
    }
    word(0x601000-16,0x1234);word(0x579604,1);word(0x579608,128);
    word(0x53e01c,200);word(0x53e00c,160);word(0x53e004,80);
    for(unsigned pass=0;pass<2;pass++){
        word(0x588afc,pass?220:160);word(0x588b00,pass?200:120);
        word(0x5429d0,pass?20:5);word(0x5429d4,pass?30:10);word(0x53e010,pass?117:17);
        int x=pass?30:15,y=pass?40:20,depth=pass?200:100;
        /* All world GPU submissions retain projected XY so clipping can
         * interpolate at the actual viewport boundary. */
        int projected_x=pass?220:205,projected_y=pass?230:210;
        assert(gp_native_engine_flat_face(0x600000));verify(x,y,projected_x,projected_y,depth);
        assert(gp_native_engine_flat_alpha(0x600000));verify(x,y,projected_x,projected_y,depth);
        assert(gp_native_engine_textured_face(0x600000,0x601000,0));verify(x,y,projected_x,projected_y,depth);
        assert(gp_native_engine_textured_alpha(0x600000,0x601000,1));verify(x,y,projected_x,projected_y,depth);
        gp_engine_view frame;assert(gp_native_engine_view(&frame));assert(frame.near_depth==1&&frame.far_depth==1000);
    }
    assert(draws==8&&gp_native_engine_end());puts("Live per-draw projected origin/dimensions/depth bias: all existing flat/textured bridge paths pass");
}
