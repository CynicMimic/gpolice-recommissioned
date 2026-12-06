#include "engine_textured_variants.h"
#include "engine_material_resolve.h"
#include "engine_live_material.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W=160, MAX_H=120, MEMORY_SIZE=0x700000 };
static uint8_t *memory;
uint32_t gp_engine_material_owner_missing(const gp_engine_material_owner *owner){
    return owner&&owner->initialized&&owner->state.known==((1u<<20)-1u)?0:1;
}
static int read_memory(void *unused,uint32_t at,void *out,size_t size){
    (void)unused;
    if(at>MEMORY_SIZE || size>MEMORY_SIZE-at)return 0;
    memcpy(out,memory+at,size);return 1;
}
static void word(uint32_t at,uint32_t value){
    assert(at<=MEMORY_SIZE-4);
    for(unsigned i=0;i<4;i++)memory[at+i]=(uint8_t)(value>>(i*8));
}
static void half(uint32_t at,uint16_t value){
    assert(at<=MEMORY_SIZE-2);memory[at]=(uint8_t)value;memory[at+1]=(uint8_t)(value>>8);
}
static void vertex(unsigned i,int x,int y,int depth){
    uint32_t at=0x620000+i*32;
    word(at,(uint16_t)x|((uint32_t)(uint16_t)-y<<16));
    word(at+0x1a,(uint32_t)depth<<16);
}
static void fixture(int height,int left){
    memset(memory,0,MEMORY_SIZE);
    word(0x53e000,0x600000);word(0x53e020,0x620000);
    half(0x600000,3);
    for(unsigned i=0;i<3;i++)half(0x600008+i*2,(uint16_t)i);
    half(0x600014,0);half(0x600016,0);
    half(0x600018,255);half(0x60001a,0);
    half(0x60001c,0);half(0x60001e,255);
    half(0x600504,2);
    word(0x5429e0+2*72,0x640000);
    word(0x5429e0+2*72+0x44,3);
    word(0x5694d0+3*24+8,0x630000);
    word(0x53e01c,255);word(0x53e00c,255);word(0x53e004,255);
    vertex(0,left,10,100);vertex(1,left+160,10,400);vertex(2,left,height-10,100);
    /* The linked textured family uses edge/UV pointers instead of indices. */
    word(0x650000,0x650100);
    for(unsigned i=0;i<3;i++){
        uint32_t e=0x650100+i*20,j=(i+1)%3;
        word(e,i<2?e+20:0);word(e+4,0x620000+i*32);word(e+8,0x620000+j*32);
        word(e+12,0x650200+i*8);word(e+16,0x650200+j*8);
        word(0x650200+i*8,i==1?16711425:0);word(0x650204+i*8,i==2?16711425:0);
    }
}
static int expected_red(int x,int y,int height,int left){
    /* Perspective UV at the pixel centre for the source triangle. */
    double b=(x+0.5-left)/160.0;
    double c=(y+0.5-10.0)/(height-20.0);
    double a=1.0-b-c;
    double u=(b/400.0)/(a/100.0+b/400.0+c/100.0);
    int texel=(int)floor(u*256.0);
    return texel<0?0:texel>255?255:texel;
}
static void run(SDL_Window *window,int height,int left,int linked){
    SDL_SetWindowSize(window,W,height);
    int drawable_w=0,drawable_h=0;
    SDL_GL_GetDrawableSize(window,&drawable_w,&drawable_h);
    assert(drawable_w==W&&drawable_h==height);
    fixture(height,left);
    gp_engine_view view={read_memory,NULL,0,W,height,0,0,0,1,1000};
    gp_engine_face gpu,original;char error[256];
    if(linked){
        const uint8_t tint[4]={255,255,255,255};
        assert(gp_engine_decode_textured_face_for_gpu(&view,0x650000,tint,&gpu,error,sizeof error));
        assert(gp_engine_decode_textured_face(&view,0x650000,tint,&original,error,sizeof error));
    }else{
        gp_engine_textured_variant vg,vo;
        assert(gp_engine_decode_textured_variant_for_gpu(&view,0x499138,0x600500,&vg,error,sizeof error));
        assert(gp_engine_decode_textured_variant(&view,0x499138,0x600500,&vo,error,sizeof error));
        gpu=vg.face;original=vo.face;
    }
    assert(gpu.vertices[0].x==left);
    assert(original.vertices[left<0?0:1].x==(left<0?0:W-1));
    const float black[3]={0,0,0};const uint8_t no_fog[3]={0,0,0};
    assert(gp_render_begin(GP_RENDER_GAME,W,height,black));
    uint8_t texels[256*4];for(unsigned i=0;i<256;i++){
        texels[i*4]=(uint8_t)i;texels[i*4+1]=0;texels[i*4+2]=0;texels[i*4+3]=255;
    }
    uint32_t texture=gp_render_texture_rgba(256,1,texels,sizeof texels,1);assert(texture);
    /* The observed legacy material state has perspective=0. The native GPU must
     * still use RHW, otherwise this edge crossing visibly shears the ramp. */
    const uint32_t required=(1u<<20)-1u; /* Complete live-owner state domain. */
    gp_engine_material_state state={.device_texture_token=1,.shade_mode=2,
        .alpha_state_id=27,.known=required,.perspective=0};
    gp_render_material source_material;
    assert(gp_engine_material_resolve(&state,1,0,1,&source_material,error,sizeof error));
    assert(source_material.affine_texture==1);
    gp_engine_material_owner owner={0};owner.initialized=1;owner.state=state;
    gp_engine_material_owner original_owner=owner;
    gp_native_material_bind(&owner,NULL);
    assert(gp_native_material_draw_projected(texture,0,gpu.vertices,gpu.vertex_count,
        gpu.indices,gpu.index_count,1,no_fog));
    assert(!memcmp(&owner,&original_owner,sizeof owner));
    gp_native_material_bind(NULL,NULL);
    assert(gp_render_end());
    uint8_t pixels[W*MAX_H*3];assert(gp_render_read_rgb(pixels,(size_t)W*height*3));
    for(int x=left<0?20:60;x<=(left<0?60:120);x+=20){
        int y=20,expected=expected_red(x,y,height,left);
        const uint8_t *actual=pixels+((size_t)y*W+x)*3;
        if(abs((int)actual[0]-expected)>2||actual[1]||actual[2]){
            fprintf(stderr,"Projected UV mismatch linked=%d %dx%d at %d,%d: actual %u expected %d\n",
                linked,W,height,x,y,actual[0],expected);abort();
        }
    }
    if(!linked&&height==120&&left==-40){
        /* The ordinary bound-owner path still honours OEM state 4=0. Its
         * affine sample differs from the projected-world path at unequal W;
         * all other material state and source geometry are identical. */
        assert(gp_render_begin(GP_RENDER_GAME,W,height,black));
        gp_native_material_bind(&owner,NULL);
        assert(gp_native_material_draw(texture,0,gpu.vertices,gpu.vertex_count,
            gpu.indices,gpu.index_count,1,no_fog));
        assert(!memcmp(&owner,&original_owner,sizeof owner));
        gp_native_material_bind(NULL,NULL);
        assert(gp_render_end());
        uint8_t affine[W*MAX_H*3];assert(gp_render_read_rgb(affine,(size_t)W*height*3));
        const size_t offset=((size_t)20*W+20)*3;
        if((int)affine[offset]-(int)pixels[offset]<25||affine[offset+1]||affine[offset+2]){
            fprintf(stderr,"Projected/ordinary material paths did not separate: %u versus %u\n",
                pixels[offset],affine[offset]);abort();
        }
    }
    assert(gp_render_texture_release(texture));
}
static void run_flat(SDL_Window *window,int height,int left){
    SDL_SetWindowSize(window,W,height);
    int drawable_w=0,drawable_h=0;SDL_GL_GetDrawableSize(window,&drawable_w,&drawable_h);
    assert(drawable_w==W&&drawable_h==height);
    fixture(height,left);
    memory[0x660000]=63;memory[0x660001]=63;memory[0x660002]=63;
    gp_engine_view view={read_memory,NULL,0x660000,W,height,0,0,0,1,1000};
    gp_engine_face gpu,original;char error[256];
    assert(gp_engine_decode_flat_face_for_gpu(&view,0x650000,&gpu,error,sizeof error));
    assert(gp_engine_decode_flat_face(&view,0x650000,&original,error,sizeof error));
    assert(gpu.vertices[0].x==left&&gpu.vertices[1].x==left+160);
    assert(original.vertices[left<0?0:1].x==(left<0?0:W-1));
    const float black[3]={0,0,0};const uint8_t no_fog[3]={0,0,0};
    gp_render_material material={GP_BLEND_OFF,0,0,0,0,0};
    assert(gp_render_begin(GP_RENDER_GAME,W,height,black));
    assert(gp_render_draw_material(&material,0,gpu.vertices,gpu.vertex_count,
        gpu.indices,gpu.index_count,1,no_fog));
    assert(gp_render_end());
    uint8_t pixels[W*MAX_H*3];assert(gp_render_read_rgb(pixels,(size_t)W*height*3));
    const int mid=height/2;
    const int inside=left<0?20:87,outside=left<0?50:100;
    const uint8_t *on=pixels+((size_t)mid*W+inside)*3;
    const uint8_t *off=pixels+((size_t)mid*W+outside)*3;
    if(on[0]<250||on[1]<250||on[2]<250||off[0]>2||off[1]>2||off[2]>2){
        fprintf(stderr,"Flat projected edge mismatch %dx%d left=%d inside=%u,%u,%u outside=%u,%u,%u\n",
            W,height,left,on[0],on[1],on[2],off[0],off[1],off[2]);abort();
    }
}
int main(void){
    memory=calloc(1,MEMORY_SIZE);assert(memory);
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    gp_render_options options={0,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Native textured clip",0,0,W,MAX_H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window&&gp_render_open(window));
    for(int linked=0;linked<2;linked++){
        run(window,120,-40,linked);run(window,120,10,linked);
        run(window,100,-40,linked);run(window,100,10,linked);
    }
    run_flat(window,120,-40);run_flat(window,120,10);
    run_flat(window,100,-40);run_flat(window,100,10);
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();free(memory);
    puts("Native world edge clip pixels: textured indexed/linked perspective UV and flat linked coverage, both edges at 4:3 and 16:10 passed");
    return 0;
}
