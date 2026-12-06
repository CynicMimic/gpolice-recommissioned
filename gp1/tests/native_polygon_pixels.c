#include "native_polygon_fixture.h"
#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>

enum {WIDTH=192,HEIGHT=144};
static const uint32_t entries[]={0x496530,0x4968ac,0x497368,0x49777c,0x497bac,0x497fd4};
static void triangle(unsigned palette_index,int x,int y,int leg,int z0,int z1,int z2) {
    polygon(3,palette_index);point(0,(int16_t)x,(int16_t)-y,(int16_t)z0);
    point(1,(int16_t)(x+leg),(int16_t)-y,(int16_t)z1);point(2,(int16_t)x,(int16_t)-(y+leg),(int16_t)z2);
}
static void sample(const uint8_t *pixels,int x,int y,const unsigned rgb[3],unsigned samples) {
    const uint8_t *actual=pixels+((size_t)y*WIDTH+x)*3;
    for(unsigned c=0;c<3;c++)if(abs((int)actual[c]-(int)rgb[c])>2) {
        fprintf(stderr,"Polygon pixel mismatch %d,%d channel%u expected%u actual%u samples%u\n",x,y,c,rgb[c],actual[c],samples);abort();
    }
}
static void edge_run(SDL_Window *window,int height,int left){
    SDL_SetWindowSize(window,WIDTH,height);
    int drawable_w=0,drawable_h=0;SDL_GL_GetDrawableSize(window,&drawable_w,&drawable_h);
    assert(drawable_w==WIDTH&&drawable_h==height);
    view.width=WIDTH;view.height=height;
    word(0x588afc,WIDTH);word(0x588b00,height);
    word(0x5429d0,0);word(0x5429d4,0);word(0x53e010,0);
    memory[view.palette+3]=63;memory[view.palette+4]=0;memory[view.palette+5]=0;
    polygon(3,1);point(0,(int16_t)left,-10,100);
    point(1,(int16_t)(left+WIDTH),-10,400);
    point(2,(int16_t)left,(int16_t)-(height-10),100);
    half(0x53dd30,0);half(0x53dd32,4);half(0x53dd34,0);
    gp_engine_polygon_variant gpu,original;char error[256];
    assert(gp_engine_decode_polygon_variant_for_gpu(&view,0x497368,0,&gpu,error,sizeof error));
    assert(gp_engine_decode_polygon_variant(&view,0x497368,0,&original,error,sizeof error));
    assert(gpu.face.vertices[0].x==left&&gpu.face.vertices[1].x==left+WIDTH);
    assert(original.face.vertices[left<0?0:1].x==(left<0?0:WIDTH-1));
    const float black[3]={0,0,0};assert(gp_render_begin(GP_RENDER_GAME,WIDTH,height,black));
    assert(gp_native_polygon_variant_entry(0x497368,0));
    assert(gp_render_end());
    uint8_t pixels[WIDTH*HEIGHT*3];assert(gp_render_read_rgb(pixels,(size_t)WIDTH*height*3));
    int x=left<0?20:103,y=height/2;
    double b=(x+0.5-left)/WIDTH,c=(y+0.5-10.0)/(height-20.0),a=1.0-b-c;
    double expected=(b*63.0/400.0)/(a/100.0+b/400.0+c/100.0);
    const uint8_t *actual=pixels+((size_t)y*WIDTH+x)*3;
    if(fabs(actual[0]-expected)>3||actual[1]>2||actual[2]>2){
        fprintf(stderr,"Gouraud clipped pixel mismatch %dx%d left=%d at=%d,%d expected=%.1f actual=%u,%u,%u\n",
            WIDTH,height,left,x,y,expected,actual[0],actual[1],actual[2]);abort();
    }
    if(left<0){
        const uint8_t *outside=pixels+((size_t)y*WIDTH+66)*3;
        assert(outside[0]<3&&outside[1]<3&&outside[2]<3);
    }
}
int main(int argc,char **argv) {
    unsigned samples=argc>1?(unsigned)strtoul(argv[1],NULL,10):0;
    assert(SDL_Init(SDL_INIT_VIDEO)==0);gp_render_options options={samples,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options) && gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Native polygon fixture",0,0,WIDTH,HEIGHT,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window && gp_render_open(window));const float black[]={0,0,0};
    if(!gp_render_begin(GP_RENDER_GAME,WIDTH,HEIGHT,black)) {
        assert(samples && strstr(gp_render_error(),"samples"));
        printf("unsupported exact sample count %u: %s\n",samples,gp_render_error());
        gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 77;
    }
    fixture();view.width=WIDTH;view.height=HEIGHT;word(0x588afc,WIDTH);word(0x588b00,HEIGHT);active=1;
    for(unsigned family=0;family<6;family++) {
        int x=4+(int)(family%3)*64,y=4+(int)(family/3)*48;
        triangle(1,x,y,40,100,200,400);
        half(0x53dd30,4);half(0x53dd32,8);half(0x53dd34,16);
        word(0x630008,262144);word(0x630014,524288);word(0x630020,1048576);
        assert(gp_native_polygon_variant_entry(entries[family],0x600500));
    }
    /* Keep the renderer's depth projection and reciprocal W intact: opaque
     * near geometry hides farther geometry, while alpha does not write depth. */
    memory[view.palette+2*3+1]=63;memory[view.palette+3*3+2]=63;memory[view.palette+4*3]=63;
    triangle(2,4,100,40,100,100,100);assert(gp_native_polygon_variant_entry(0x496530,0));
    triangle(3,4,100,40,400,400,400);assert(gp_native_polygon_variant_entry(0x496530,0));
    triangle(4,4,100,40,50,50,50);assert(gp_native_polygon_variant_entry(0x4968ac,0));
    triangle(3,4,100,16,75,75,75);assert(gp_native_polygon_variant_entry(0x496530,0));
    assert(gp_render_end());uint8_t actual[WIDTH*HEIGHT*3];assert(gp_render_read_rgb(actual,sizeof actual));
    const int probes[][2]={{5,5},{20,5},{5,20},{10,10}};
    const unsigned palette[]={63,32,17};
    for(unsigned family=0;family<6;family++)for(unsigned p=0;p<sizeof probes/sizeof *probes;p++) {
        int x=4+(int)(family%3)*64+probes[p][0],y=4+(int)(family/3)*48+probes[p][1];
        double b=(probes[p][0]+0.5)/40,c=(probes[p][1]+0.5)/40,a=1-b-c;
        unsigned rgb[3];
        for(unsigned channel=0;channel<3;channel++) {
            double value=palette[channel]*4;
            /* This explicitly checks the existing native perspective-color
             * policy at unequal depths. It is not an original-hardware pixel
             * oracle; original source colors are independently compared in
             * native_polygon_original.py. Historical driver policy is bounded
             * in the feature documentation, rather than silently assumed. */
            if(family>=2)value=(a*palette[channel]/100+b*(palette[channel]*2)/200+c*(palette[channel]*4)/400)/(a/100+b/200+c/400);
            if(family&1)value*=128.0/255;
            rgb[channel]=(unsigned)lround(value);
        }
        sample(actual,x,y,rgb,samples);
    }
    const unsigned blue[]={0,0,252},blend[]={126,125,0},zero[]={0,0,0};
    sample(actual,8,104,blue,samples);sample(actual,26,104,blend,samples);sample(actual,190,142,zero,samples);
    gp_render_info info;assert(gp_render_get_info(&info));assert(info.samples==samples && info.submitted_packets==10 && info.draw_calls<=10);
    gp_render_present();assert(gp_render_get_info(&info));assert(info.presented_frames==1 && info.last_present_phase==GP_RENDER_GAME);
    edge_run(window,144,-40);edge_run(window,144,10);
    edge_run(window,120,-40);edge_run(window,120,10);
    printf("Native polygon pixels: six source families, differing-depth color policy, material alpha, opaque depth, plus Gouraud edge interpolation at 4:3/16:10; samples=%u renderer=%s\n",samples,info.renderer);
    free(memory);gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 0;
}
