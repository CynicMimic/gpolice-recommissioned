#include "engine_aux_primitives.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {WIDTH=160,HEIGHT=120};
int gp_native_engine_view(gp_engine_view *view){(void)view;return 0;}
static void paint(const gp_engine_aux_input *input,const gp_engine_rect *viewport,int extend,int alpha){
    gp_engine_aux_primitive primitive;char error[128];
    assert(gp_engine_decode_aux(input,viewport,extend,alpha,&primitive,error,sizeof error));
    if(!primitive.vertex_count)return;
    if(!primitive.alpha_blend)for(unsigned i=0;i<4;i++)primitive.vertices[i].rgba[3]=255;
    assert(gp_render_draw(GP_RENDER_UI,0,primitive.vertices,4,primitive.indices,6));
}
static const uint8_t *pixel(const uint8_t *pixels,int x,int y){return pixels+((size_t)y*WIDTH+x)*3;}
static void near(const uint8_t *pixels,int x,int y,int r,int g,int b,int tolerance){
    const uint8_t *p=pixel(pixels,x,y);int expected[]={r,g,b};
    for(int c=0;c<3;c++)if(abs((int)p[c]-expected[c])>tolerance){
        fprintf(stderr,"Aux pixel mismatch (%d,%d) channel %d expected %d actual %u\n",x,y,c,expected[c],p[c]);abort();
    }
}
int main(int argc,char **argv){
    unsigned samples=argc>1?(unsigned)strtoul(argv[1],NULL,10):0;
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    gp_render_options options={samples,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Native auxiliary pixel fixture",0,0,WIDTH,HEIGHT,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window&&gp_render_open(window));const float black[3]={0};
    if(!gp_render_begin(GP_RENDER_GAME,WIDTH,HEIGHT,black)){
        assert(samples&&strstr(gp_render_error(),"samples"));
        printf("unsupported exact sample count %u: %s\n",samples,gp_render_error());
        gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 77;
    }
    gp_engine_rect viewport={0,0,WIDTH,HEIGHT};
    gp_engine_aux_input input={.entry=0x4a00cc,.x=8,.y=8,.width=32,.height=32,
        .arguments={63,0,0,0,0,63,0,255}};
    paint(&input,&viewport,0,1); /* Vertical red-to-blue source gradient. */
    input.x=48;input.y=8;input.arguments[6]=1;paint(&input,&viewport,0,1);
    input.x=(uint32_t)-8;input.y=55;input.width=24;input.height=20;
    input.arguments[0]=0;input.arguments[1]=63;input.arguments[2]=0;
    input.arguments[3]=0;input.arguments[4]=63;input.arguments[5]=0;
    input.arguments[7]=128;paint(&input,&viewport,1,1); /* Clipped half alpha. */
    gp_engine_aux_input quad={.entry=0x49efc8,
        .points={0x00480060,0x00480078,0x00600078,0x00600060},
        .arguments={0x000000fc,0,255}};
    paint(&quad,&viewport,0,0); /* First corner carries colour; other three are black. */
    assert(gp_render_end());uint8_t pixels[WIDTH*HEIGHT*3];assert(gp_render_read_rgb(pixels,sizeof pixels));
    near(pixels,12,12,218,0,34,10);near(pixels,12,35,31,0,221,10);
    near(pixels,52,12,218,0,34,10);near(pixels,75,12,31,0,221,10);
    near(pixels,5,60,0,128,0,3);near(pixels,20,60,0,0,0,2);
    const uint8_t *corner=pixel(pixels,97,73),*far=pixel(pixels,119,95);
    assert(corner[1]>far[1]&&corner[1]>100&&far[1]<20);
    gp_render_info info;assert(gp_render_get_info(&info));assert(info.samples==samples&&info.submitted_packets==4&&info.draw_calls<=4);
    printf("Native auxiliary GL pixels: gradient orientations, viewport crop, alpha, corner-colour ramp; samples=%u renderer=%s\n",samples,info.renderer);
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 0;
}
