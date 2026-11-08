#include "engine_line_variants.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *memory;
static gp_engine_view view;
static int reader(void *context,uint32_t address,void *out,size_t size) {
    (void)context;if(address>0x600000 || size>0x600000-address)return 0;
    memcpy(out,memory+address,size);return 1;
}
static void word(uint32_t address,uint32_t value) {
    for(unsigned i=0;i<4;i++)memory[address+i]=(uint8_t)(value>>(i*8));
}
int gp_native_engine_view(gp_engine_view *out) {*out=view;return 1;}
static const uint8_t *brightest(const uint8_t *pixels,int x,int y) {
    const uint8_t *best=pixels+((size_t)y*160+x)*3;
    for(int dy=-1;dy<=1;dy++) {
        const uint8_t *p=pixels+((size_t)(y+dy)*160+x)*3;
        if((unsigned)p[0]+p[1]+p[2]>(unsigned)best[0]+best[1]+best[2])best=p;
    }
    return best;
}
int main(int argc,char **argv) {
    unsigned samples=argc>1?(unsigned)strtoul(argv[1],NULL,10):0;
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    gp_render_options options={samples,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options));assert(gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Native line pixel fixture",0,0,160,120,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window && gp_render_open(window));const float black[]={0,0,0};
    if(!gp_render_begin(GP_RENDER_GAME,160,120,black)) {
        assert(samples && strstr(gp_render_error(),"samples"));
        printf("unsupported exact sample count %u: %s\n",samples,gp_render_error());
        gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 77;
    }
    memory=calloc(1,0x600000);assert(memory);
    view=(gp_engine_view){reader,NULL,0x5419cc,160,120,80,60,0,1,1000};
    word(0x53e0b8,0x1000);word(0x100c,0x1100);word(0x588afc,160);word(0x579604,1);
    word(0x5429d0,80);word(0x5429d4,60);
    for(unsigned i=0;i<7;i++)word(0x2004+i*4,(unsigned[]){255,0,0,0,0,255,255}[i]);
    assert(gp_native_line_variant_entry(0x495568,10,20,140,20,0x2000));
    word(0x201c,128);
    assert(gp_native_line_variant_entry(0x495568,10,30,140,30,0x2000));
    word(0x201c,255);
    assert(gp_native_line_variant_entry(0x4960bc,10,40,140,40,0x2000));
    /* A disabled original alpha state must still produce a visible line when
     * the raw original vertex alpha is zero. */
    word(0x579604,0);word(0x201c,0);
    assert(gp_native_line_variant_entry(0x495568,10,50,140,50,0x2000));
    word(0x579604,1);memory[view.palette+9]=63;memory[view.palette+10]=20;memory[view.palette+11]=5;
    word(0x2004,3);word(0x2008,0);
    assert(gp_native_line_variant_entry(0x495020,(uint32_t)-70,(uint32_t)-20,60,(uint32_t)-20,0x2000));
    view.origin_x=20;view.origin_y=100;
    word(0x5429d0,20);word(0x5429d4,100);
    assert(gp_native_line_variant_entry(0x4958a0,10,10,100,10,0x2000));
    assert(gp_render_end());uint8_t pixels[160*120*3];assert(gp_render_read_rgb(pixels,sizeof pixels));
    const uint8_t *left=brightest(pixels,20,20),*right=brightest(pixels,130,20);
    assert(left[0]>75 && left[0]>left[2]*3 && right[2]>75 && right[2]>right[0]*3);
    const uint8_t *opaque=brightest(pixels,70,20),*alpha=brightest(pixels,70,30);
    assert((unsigned)opaque[0]+opaque[2]>(unsigned)alpha[0]+alpha[2]+25);
    assert(alpha[0]>20 && alpha[2]>20 && !alpha[1]);
    const uint8_t *quad=brightest(pixels,70,40),*disabled=brightest(pixels,70,50);
    assert(quad[0]>40 && quad[2]>40 && disabled[0]>40 && disabled[2]>40);
    const uint8_t *indexed=brightest(pixels,70,80),*indexed_quad=brightest(pixels,70,90);
    assert(indexed[0]>75 && indexed[0]>indexed[1]*2 && indexed[1]>indexed[2]*2);
    assert(indexed_quad[0]>75 && indexed_quad[0]>indexed_quad[1]*2 && indexed_quad[1]>indexed_quad[2]*2);
    const uint8_t *clear=pixels+((size_t)110*160+70)*3;assert(!clear[0] && !clear[1] && !clear[2]);
    gp_render_info info;assert(gp_render_get_info(&info));assert(info.samples==samples && info.submitted_packets==6 && info.draw_calls<=6);
    printf("Native line pixels: gradient, alpha, indexed palette, original quads; samples=%u renderer=%s\n",samples,info.renderer);
    free(memory);gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 0;
}
