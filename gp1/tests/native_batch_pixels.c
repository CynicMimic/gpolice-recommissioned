#include "native_render.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W=80,H=60,FRAMES=9 };
static const float black[3]={0,0,0};
static const uint8_t no_fog[3]={0,0,0};
/* Bit 0 disables adjacent-material batching; bit 1 disables ordered streaming. */
static uint8_t captures[4][FRAMES][W*H*3];
static gp_render_material opaque={GP_BLEND_OFF,0,0,0,0,0};
static gp_render_material alpha={GP_BLEND_ALPHA,0,0,0,0,0};
static gp_render_material flat={GP_BLEND_OFF,0,0,0,1,0};
static gp_render_material affine={GP_BLEND_OFF,0,0,0,0,1};

static void quad(const gp_render_material *material,uint32_t texture,
                 int x0,int y0,int x1,int y1,uint8_t red,uint8_t green,uint8_t blue,uint8_t opacity){
    const gp_render_vertex v[]={
        {(float)x0,(float)y0,.5f,1,0,0,{red,green,blue,opacity}},
        {(float)x1,(float)y0,.5f,1,1,0,{red,green,blue,opacity}},
        {(float)x1,(float)y1,.5f,1,1,1,{red,green,blue,opacity}},
        {(float)x0,(float)y1,.5f,1,0,1,{red,green,blue,opacity}}};
    const uint32_t indices[]={0,1,2,0,2,3};
    assert(gp_render_draw_material(material,texture,v,4,indices,6,1,no_fog));
}
static void triangle_packet(const gp_render_material *material,size_t vertices,
                            size_t indices,uint8_t red,uint8_t green,uint8_t blue){
    gp_render_vertex *v=malloc(vertices*sizeof *v);
    uint32_t *ix=malloc(indices*sizeof *ix);
    assert(v&&ix&&vertices>=3&&indices%3==0);
    const gp_render_vertex corners[]={
        {25,10,.5f,1,0,0,{red,green,blue,255}},
        {65,10,.5f,1,1,0,{red,green,blue,255}},
        {45,50,.5f,1,0,1,{red,green,blue,255}}};
    for(size_t i=0;i<vertices;i++)v[i]=corners[i%3];
    /* Padding is degenerate; the final triangle is the visible packet. */
    for(size_t i=0;i<indices;i++)ix[i]=i<indices-3?0:(uint32_t)(i-(indices-3));
    assert(gp_render_draw_material(material,0,v,vertices,ix,indices,1,no_fog));
    free(ix);free(v);
}
static void end_capture(unsigned mode,unsigned frame){
    assert(gp_render_end());
    assert(gp_render_read_rgb(captures[mode][frame],sizeof captures[mode][frame]));
}
static const uint8_t *pixel(unsigned mode,unsigned frame,int x,int y){
    return captures[mode][frame]+((size_t)y*W+x)*3;
}
static void run(SDL_Window *window,unsigned mode){
    assert(setenv("GP_RENDER_BATCH",(mode&1)?"0":"1",1)==0);
    assert(setenv("GP_RENDER_STREAM",(mode&2)?"0":"1",1)==0);
    gp_render_options options={0,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options)&&gp_render_open(window));
    gp_render_info before,after;assert(gp_render_get_info(&before));

    /* Same blend state and texture must retain submission order. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    quad(&alpha,0,10,10,50,50,255,0,0,128);
    quad(&alpha,0,10,10,50,50,0,0,255,128);
    end_capture(mode,0);
    assert(gp_render_get_info(&after));
    assert(after.submitted_packets-before.submitted_packets==2);
    assert(after.draw_calls-before.draw_calls==((mode&1)?2:1));
    const uint8_t *blend=pixel(mode,0,20,20);
    assert(blend[0]>40&&blend[2]>110);

    /* Creating, updating and releasing a texture each flush earlier draws. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    quad(&opaque,0,1,1,10,10,0,255,0,255);
    const uint8_t red[]={255,0,0,255},blue[]={0,0,255,255};
    uint32_t image=gp_render_texture_rgba(1,1,red,sizeof red,1);assert(image);
    quad(&opaque,image,10,10,35,50,255,255,255,255);
    assert(gp_render_texture_update_rgba(image,1,1,blue,sizeof blue));
    quad(&opaque,image,45,10,70,50,255,255,255,255);
    assert(gp_render_texture_release(image));
    uint8_t live[4];assert(gp_render_debug_color_at(20,20,live));
    assert(live[0]>250&&live[1]<5&&live[2]<5);
    end_capture(mode,1);
    assert(gp_render_get_info(&after));
    assert(after.submitted_packets-before.submitted_packets==5);
    assert(after.draw_calls-before.draw_calls==((mode&1)?5:4));
    const uint8_t *old=pixel(mode,1,20,20),*updated=pixel(mode,1,50,20);
    assert(old[0]>250&&old[2]<5&&updated[2]>250&&updated[0]<5);

    /* Suppressed packets never enter a batch; lines follow earlier triangles. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    quad(&opaque,0,10,10,30,40,255,0,0,255);
    gp_render_suppress_draws(1);
    quad(&opaque,0,10,10,30,40,0,255,0,255);
    assert(gp_render_suppressed_draws()==1);
    gp_render_suppress_draws(0);
    gp_render_vertex line[]={
        {45,20,.5f,1,0,0,{0,0,255,255}},
        {70,20,.5f,1,0,0,{0,0,255,255}}};
    assert(gp_render_lines_material(&opaque,line,2));
    float depth=0;assert(gp_render_debug_depth_at(20,20,&depth));
    assert(isfinite(depth));
    end_capture(mode,2);
    assert(gp_render_get_info(&after));
    assert(after.submitted_packets-before.submitted_packets==7);
    assert(after.draw_calls-before.draw_calls==((mode&1)?7:6));
    assert(pixel(mode,2,20,20)[0]>250&&pixel(mode,2,20,20)[1]<5);

    /* Exceed the bounded vertex batch and retain all logical packets. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    for(unsigned i=0;i<2050;i++)quad(&opaque,0,5,5,15,15,80,160,40,255);
    end_capture(mode,3);
    assert(gp_render_get_info(&after));
    assert(after.submitted_packets-before.submitted_packets==2057);
    assert(after.draw_calls-before.draw_calls==((mode&1)?2057:8));

    /* Different textures, fog, shade and UV modes must keep draw order across
     * lines and triangles, even when each state change ends a batch. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    const uint8_t white[]={255,255,255,255},green[]={0,255,0,255};
    uint32_t texture_a=gp_render_texture_rgba(1,1,white,sizeof white,0);
    uint32_t texture_b=gp_render_texture_rgba(1,1,green,sizeof green,0);
    assert(texture_a&&texture_b);
    quad(&opaque,texture_a,5,5,70,55,50,50,180,255);
    quad(&flat,texture_b,15,10,60,50,255,255,255,255);
    const gp_render_vertex fogged[]={
        {20,15,.5f,1,0,0,{255,0,0,192}},
        {65,15,.5f,1,1,0,{255,0,0,192}},
        {65,45,.5f,1,1,1,{255,0,0,192}},
        {20,45,.5f,1,0,1,{255,0,0,192}}};
    const uint32_t quad_indices[]={0,1,2,0,2,3};
    const uint8_t fog_color[]={20,30,220};
    assert(gp_render_draw_material(&alpha,texture_a,fogged,4,quad_indices,6,.4f,fog_color));
    gp_render_vertex cross[]={
        {10,30,.5f,1,0,0,{255,255,0,255}},
        {70,30,.5f,1,0,0,{255,255,0,255}}};
    assert(gp_render_lines_material(&opaque,cross,2));
    quad(&affine,texture_b,30,20,55,45,255,255,255,255);
    end_capture(mode,4);
    assert(pixel(mode,4,40,30)[1]>100);
    assert(gp_render_texture_release(texture_a));
    assert(gp_render_texture_release(texture_b));

    /* 2049 incompatible packets cross only the command cap (2048). */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    for(unsigned i=0;i<2049;i++)
        quad((i&1)?&opaque:&flat,0,25,15,65,45,(i&1)?0:180,(i&1)?200:0,0,255);
    end_capture(mode,5);
    assert(pixel(mode,5,40,30)[0]>100);

    /* 129 x 256 vertices cross the stream vertex cap (32768) while only
     * using 129 commands and 387 indices. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    for(unsigned i=0;i<129;i++)
        triangle_packet(&opaque,256,3,(i&1)?0:200,(i&1)?200:0,0);
    end_capture(mode,6);
    assert(pixel(mode,6,45,25)[0]>100);

    /* 164 x 600 indices cross the stream index cap (98304) with only
     * 656 vertices. Degenerate padding avoids unnecessary raster work. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    for(unsigned i=0;i<164;i++)
        triangle_packet(&opaque,4,600,(i&1)?0:200,(i&1)?200:0,0);
    end_capture(mode,7);
    assert(pixel(mode,7,45,25)[1]>100);

    /* A packet larger than the vertex stream follows a queued draw. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    quad(&opaque,0,20,5,70,55,200,0,0,255);
    triangle_packet(&opaque,32769,3,0,0,200);
    end_capture(mode,8);
    assert(pixel(mode,8,45,25)[2]>100);

    /* A completed queue must not leak into the following clear frame. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    assert(gp_render_end());
    uint8_t empty[W*H*3];
    assert(gp_render_read_rgb(empty,sizeof empty));
    for(size_t i=0;i<sizeof empty;i++)assert(empty[i]==0);
    gp_render_close();
}
static void deferred_error(SDL_Window *window,int stream_enabled){
    assert(setenv("GP_RENDER_BATCH","1",1)==0);
    assert(setenv("GP_RENDER_STREAM",stream_enabled?"1":"0",1)==0);
    gp_render_options options={0,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options)&&gp_render_open(window));
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    quad(&opaque,0,5,5,25,25,255,0,0,255); /* Valid; stays queued. */
    typedef void (*enable_fn)(unsigned int);
    enable_fn gl_enable=(enable_fn)SDL_GL_GetProcAddress("glEnable");
    assert(gl_enable);
    gl_enable(0xffffffffu); /* Inject GL_INVALID_ENUM before the queued flush. */
    assert(!gp_render_end());
    assert(strstr(gp_render_error(),"OpenGL error"));
    assert(!gp_render_begin(GP_RENDER_GAME,W,H,black));
    assert(strstr(gp_render_error(),"Previous native batch submission failed"));
    gp_render_close();
    assert(gp_render_configure(&options)&&gp_render_open(window));
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    assert(gp_render_end());
    gp_render_close();
}
int main(void){
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    gp_render_options options={0,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Native batch pixels",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window);
    for(unsigned mode=0;mode<4;mode++)run(window,mode);
    for(unsigned mode=1;mode<4;mode++)
        assert(memcmp(captures[0],captures[mode],sizeof captures[0])==0);
    deferred_error(window,1);
    deferred_error(window,0);
    SDL_DestroyWindow(window);SDL_Quit();
    puts("Native batch pixels: exact RGB equality across batch and stream modes, ordered states, independent caps, oversized packet, lifecycle and deferred error passed");
    return 0;
}
