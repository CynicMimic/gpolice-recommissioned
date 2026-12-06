#include "engine_rect.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *memory;
static int reader(void *context,uint32_t address,void *out,size_t size) {
    (void)context;if(address>0x600000 || size>0x600000-address)return 0;
    memcpy(out,memory+address,size);return 1;
}
static void word(uint32_t address,uint32_t value) {
    for(unsigned i=0;i<4;i++)memory[address+i]=(uint8_t)(value>>(i*8));
}
int gp_native_engine_view(gp_engine_view *out) {
    *out=(gp_engine_view){.read=reader,.width=160,.height=120};return 1;
}
static void rectangle(int x,int y,int width,int height,unsigned extend,unsigned alpha_enabled,
                      unsigned r,unsigned g,unsigned b,unsigned a) {
    word(0x57969c,extend);word(0x579604,alpha_enabled);
    word(0x2004,r);word(0x2008,g);word(0x200c,b);word(0x2010,a);
    assert(gp_native_rectangle_entry((uint32_t)x,(uint32_t)y,(uint32_t)width,(uint32_t)height,0x2000));
}
static void expected_rectangle(uint8_t *expected,int x,int y,int width,int height,unsigned r,unsigned g,unsigned b) {
    for(int yy=y;yy<y+height;yy++)for(int xx=x;xx<x+width;xx++) {
        assert(xx>=0 && xx<160 && yy>=0 && yy<120);
        uint8_t *p=expected+((size_t)yy*160+xx)*3;p[0]=(uint8_t)r;p[1]=(uint8_t)g;p[2]=(uint8_t)b;
    }
}
int main(int argc,char **argv) {
    unsigned samples=argc>1?(unsigned)strtoul(argv[1],NULL,10):0;
    assert(SDL_Init(SDL_INIT_VIDEO)==0);gp_render_options options={samples,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options) && gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Native rectangle fixture",0,0,160,120,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window && gp_render_open(window));const float black[]={0,0,0};
    if(!gp_render_begin(GP_RENDER_GAME,160,120,black)) {
        assert(samples && strstr(gp_render_error(),"samples"));
        printf("unsupported exact sample count %u: %s\n",samples,gp_render_error());
        gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 77;
    }
    memory=calloc(1,0x600000);assert(memory);
    word(0x53e0b8,0x1000);word(0x100c,0x1100);word(0x1118,160);word(0x111c,120);
    rectangle(10,10,20,10,0,1,63,20,5,255);
    rectangle(40,10,20,10,1,1,5,20,63,255);
    rectangle(10,30,20,10,1,1,0,63,0,128);
    rectangle(40,30,20,10,1,0,63,0,0,0);
    rectangle(70,30,20,10,1,1,63,63,63,0);
    rectangle(-5,50,10,10,1,1,0,0,63,255);
    rectangle(100,10,1,1,0,1,63,63,63,255);
    rectangle(104,10,1,1,1,1,63,63,63,255);
    rectangle(161,10,1,1,1,1,63,63,63,255); /* Empty after clipping: no draw. */
    word(0x1108,20);word(0x110c,20);word(0x1118,100);word(0x111c,80);
    rectangle(98,78,50,50,1,1,63,63,0,255);
    assert(gp_render_end());uint8_t actual[160*120*3],expected[160*120*3]={0};
    assert(gp_render_read_rgb(actual,sizeof actual));
    /* Independent expected pixel rectangles retain the original endpoint
     * distinction. No half-pixel shift or width normalization is applied. */
    expected_rectangle(expected,10,10,19,9,252,80,20);
    expected_rectangle(expected,40,10,20,10,20,80,252);
    expected_rectangle(expected,10,30,20,10,0,126,0);
    expected_rectangle(expected,40,30,20,10,252,0,0);
    expected_rectangle(expected,0,50,5,10,0,0,252);
    expected_rectangle(expected,104,10,1,1,252,252,252);
    expected_rectangle(expected,118,98,3,3,252,252,0);
    unsigned lit=0;
    for(size_t i=0;i<sizeof actual;i++) {
        if(abs((int)actual[i]-expected[i])>1) {
            fprintf(stderr,"Rectangle pixel mismatch x%zu y%zu channel%zu: expected%u actual%u samples%u\n",
                i/3%160,i/3/160,i%3,expected[i],actual[i],samples);abort();
        }
        lit+=actual[i]!=0;
    }
    gp_render_info info;assert(gp_render_get_info(&info));assert(info.samples==samples && info.submitted_packets==9 && info.draw_calls<=9);
    printf("Native rectangle pixels: both endpoint modes, degenerate/empty, clipping/origin, RGB6 and alpha-enable; samples=%u lit_channels=%u renderer=%s\n",samples,lit,info.renderer);
    free(memory);gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 0;
}
