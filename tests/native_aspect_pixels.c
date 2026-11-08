#include "../src/render/native_render.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>

static void white_frame(gp_render_phase phase,int width,int height,uint8_t *pixels){
    const float black[]={0,0,0};
    gp_render_vertex v[]={
        {0,0,.2f,1,0,0,{255,255,255,255}},
        {width,0,.2f,1,0,0,{255,255,255,255}},
        {width,height,.2f,1,0,0,{255,255,255,255}},
        {0,height,.2f,1,0,0,{255,255,255,255}}};
    const uint32_t ix[]={0,1,2,0,2,3};
    assert(gp_render_begin(phase,width,height,black));
    assert(gp_render_draw(GP_RENDER_UI,0,v,4,ix,6));
    assert(gp_render_end());assert(gp_render_read_rgb(pixels,80*60*3));
    gp_render_present();
}
static int pixel(const uint8_t *p,int x,int y){return p[(y*80+x)*3];}
int main(void){
    gp_render_options options={0,0,GP_RENDER_BILINEAR,1,0,0,GP_RENDER_ASPECT_16_9};
    assert(gp_render_configure(&options));
    if(SDL_Init(SDL_INIT_VIDEO))return 77;
    assert(gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("native aspect pixels",0,0,80,60,SDL_WINDOW_HIDDEN|SDL_WINDOW_OPENGL);
    if(!window){SDL_Quit();return 77;}
    assert(gp_render_open(window));
    uint8_t pixels[80*60*3];white_frame(GP_RENDER_GAME,160,90,pixels);
    assert(pixel(pixels,40,2)==0&&pixel(pixels,40,30)==255&&pixel(pixels,40,58)==0);
    gp_render_info info;assert(gp_render_get_info(&info));
    assert(info.x==0&&info.y==7&&info.width==80&&info.height==45);
    white_frame(GP_RENDER_FRONTEND,640,480,pixels);
    assert(pixel(pixels,40,2)==255&&pixel(pixels,40,30)==255&&pixel(pixels,40,58)==255);
    printf("native viewport pixels: 16:9 game letterbox, 4:3 menu full output; %s\n",info.renderer);
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 0;
}
