#include "native_render.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
static const float black[3]={0};
static uint8_t pixels[64*48*3];
static void quad(uint32_t texture,int x,int width,uint8_t red,uint8_t green,uint8_t blue){
    gp_render_vertex v[]={
        {x,0,.5f,1,0,0,{red,green,blue,255}},
        {x+width,0,.5f,1,1,0,{red,green,blue,255}},
        {x+width,48,.5f,1,1,1,{red,green,blue,255}},
        {x,48,.5f,1,0,1,{red,green,blue,255}}};
    const uint32_t idx[]={0,1,2,0,2,3};assert(gp_render_draw(GP_RENDER_UI,texture,v,4,idx,6));
}
static gp_render_info end(void){gp_render_info info;assert(gp_render_end());assert(gp_render_read_rgb(pixels,sizeof pixels));gp_render_present();assert(gp_render_get_info(&info));return info;}
static void pixel(int x,int red,int green,int blue){const uint8_t *p=pixels+(24*64+x)*3;assert(p[0]==red&&p[1]==green&&p[2]==blue);}
int main(int argc,char **argv){
    unsigned samples=argc>1?strtoul(argv[1],NULL,10):0;
    assert(SDL_Init(SDL_INIT_VIDEO)==0);gp_render_options options={samples,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *w=SDL_CreateWindow("Native frontend cache",0,0,64,48,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(w&&gp_render_open(w));
    assert(gp_render_begin(GP_RENDER_FRONTEND,64,48,black));quad(0,0,64,255,0,0);gp_render_info first=end();pixel(16,255,0,0);
    assert(gp_render_begin(GP_RENDER_FRONTEND,64,48,black));quad(0,0,64,255,0,0);gp_render_info same=end();pixel(16,255,0,0);
    assert(same.draw_calls==first.draw_calls&&same.frontend_reused_frames==first.frontend_reused_frames+1);
    assert(first.presented_frames==1&&same.presented_frames==1&&same.frontend_skipped_presentations==1);
    SDL_Event event={0};event.type=SDL_WINDOWEVENT;event.window.windowID=SDL_GetWindowID(w);event.window.event=SDL_WINDOWEVENT_EXPOSED;
    assert(SDL_PushEvent(&event)==1);
    assert(gp_render_begin(GP_RENDER_FRONTEND,64,48,black));quad(0,0,64,255,0,0);gp_render_info exposed=end();
    assert(exposed.presented_frames==2&&exposed.draw_calls==first.draw_calls);pixel(16,255,0,0);
    SDL_Delay(1005);
    assert(gp_render_begin(GP_RENDER_FRONTEND,64,48,black));quad(0,0,64,255,0,0);gp_render_info refreshed=end();
    assert(refreshed.presented_frames==3&&refreshed.draw_calls==first.draw_calls);
    assert(gp_render_begin(GP_RENDER_FRONTEND,64,48,black));quad(0,0,64,0,255,0);quad(0,32,32,255,0,0);end();pixel(16,0,255,0);pixel(48,255,0,0);
    assert(gp_render_begin(GP_RENDER_FRONTEND,64,48,black));quad(0,0,64,0,255,0);end();pixel(48,0,255,0);
    uint8_t rgba[]={0,0,255,255};uint32_t texture=gp_render_texture_rgba(1,1,rgba,4,1);assert(texture);
    assert(gp_render_begin(GP_RENDER_FRONTEND,64,48,black));quad(texture,0,64,255,255,255);end();pixel(16,0,0,255);
    assert(gp_render_begin(GP_RENDER_FRONTEND,64,48,black));quad(texture,0,64,255,255,255);
    rgba[0]=rgba[1]=255;assert(gp_render_texture_update_rgba(texture,1,1,rgba,4));
    quad(texture,32,32,255,255,255);end();pixel(16,0,0,255);pixel(48,255,255,255);
    assert(gp_render_texture_release(texture));gp_render_close();SDL_DestroyWindow(w);SDL_Quit();
    puts("PASS native frontend cache pixels: reuse, skipped swap, expose/periodic refresh, pulse, shorter list, texture mutation ordering");return 0;
}
