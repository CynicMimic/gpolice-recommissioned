#include "native_render.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W=64,H=48 };
static const uint8_t no_fog[3]={0,0,0};
static void quad(const gp_render_material *material,int left,int right,int top,int bottom,
                 float depth,uint8_t red,uint8_t green,uint8_t blue,uint8_t alpha){
    gp_render_vertex vertices[4]={
        {(float)left,(float)top,depth,1,0,0,{red,green,blue,alpha}},
        {(float)right,(float)top,depth,1,0,0,{red,green,blue,alpha}},
        {(float)right,(float)bottom,depth,1,0,0,{red,green,blue,alpha}},
        {(float)left,(float)bottom,depth,1,0,0,{red,green,blue,alpha}}};
    const uint32_t indices[]={0,1,2,0,2,3};
    assert(gp_render_draw_material(material,0,vertices,4,indices,6,1,no_fog));
}
static void pixel(const uint8_t *rgb,int x,int y,int red,int green,int blue){
    const uint8_t *p=rgb+((size_t)y*W+x)*3;
    if(abs((int)p[0]-red)>1||abs((int)p[1]-green)>1||abs((int)p[2]-blue)>1){
        fprintf(stderr,"material pixel(%d,%d): got %u,%u,%u expected %d,%d,%d\n",
                x,y,p[0],p[1],p[2],red,green,blue);abort();
    }
}
static void coloured_triangle(const gp_render_material *material){
    const gp_render_vertex vertices[]={
        {2,2,.3f,1,0,0,{240,10,10,255}},
        {62,2,.3f,1,0,0,{10,240,10,255}},
        {2,46,.3f,1,0,0,{10,10,240,255}}};
    const uint32_t indices[]={0,1,2};
    assert(gp_render_draw_material(material,0,vertices,3,indices,3,1,no_fog));
}
static void textured_triangle(const gp_render_material *material,uint32_t texture){
    const gp_render_vertex vertices[]={
        {2,2,.3f,1,0,0,{255,255,255,255}},
        {62,2,.3f,.25f,1,0,{255,255,255,255}},
        {2,46,.3f,1,0,1,{255,255,255,255}}};
    const uint32_t indices[]={0,1,2};
    assert(gp_render_draw_material(material,texture,vertices,3,indices,3,1,no_fog));
}
int main(int argc,char **argv){
    unsigned samples=argc>1?(unsigned)strtoul(argv[1],NULL,10):0;
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    gp_render_options options={samples,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Native material fixture",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window&&gp_render_open(window));
    const float black[3]={0,0,0};
    if(!gp_render_begin(GP_RENDER_GAME,W,H,black)){
        assert(samples&&strstr(gp_render_error(),"samples"));
        printf("unsupported exact sample count %u: %s\n",samples,gp_render_error());
        gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 77;
    }
    const gp_render_material one_no_write={GP_BLEND_ONE_ONE,1,0,0};
    const gp_render_material one_write={GP_BLEND_ONE_ONE,1,1,0};
    const gp_render_material opaque={GP_BLEND_OFF,1,1,0};
    /* ONE/ONE adds full source RGB even with zero source alpha. */
    quad(&one_no_write,2,18,4,20,.2f,100,0,0,0);
    quad(&one_no_write,2,18,4,20,.2f,100,0,0,0);
    quad(&one_write,22,38,4,20,.2f,100,0,0,0);
    quad(&opaque,22,38,4,20,.6f,0,60,0,255); /* Rejected by depth. */
    quad(&one_no_write,42,58,4,20,.2f,100,0,0,0);
    quad(&opaque,42,58,4,20,.6f,0,60,0,255); /* Drawn through alpha-free front. */
    assert(gp_render_end());uint8_t rgb[W*H*3];assert(gp_render_read_rgb(rgb,sizeof rgb));
    pixel(rgb,10,10,200,0,0);pixel(rgb,30,10,100,0,0);pixel(rgb,50,10,0,60,0);
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    quad(&opaque,0,W,0,H,.9f,0,0,100,255);
    const gp_render_material alpha_write={GP_BLEND_ALPHA,1,1,0};
    const gp_render_material alpha_no_write={GP_BLEND_ALPHA,1,0,0};
    quad(&alpha_write,2,18,4,20,.2f,100,0,0,128);
    quad(&opaque,2,18,4,20,.6f,0,60,0,255);
    quad(&alpha_no_write,42,58,4,20,.2f,100,0,0,128);
    quad(&opaque,42,58,4,20,.6f,0,60,0,255);
    assert(gp_render_end()&&gp_render_read_rgb(rgb,sizeof rgb));
    pixel(rgb,10,10,50,0,50);pixel(rgb,50,10,0,60,0);
    /* A keyed transparent texel is discarded before vertex alpha, while
     * a solid texel with low vertex alpha still blends. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    quad(&opaque,0,W,0,H,.9f,0,0,100,255);
    const uint8_t texels[]={255,0,0,0, 255,0,0,255};
    uint32_t texture=gp_render_texture_rgba(2,1,texels,sizeof texels,1);assert(texture);
    const gp_render_material keyed_alpha={GP_BLEND_ALPHA,0,0,1};
    gp_render_vertex keyed[4]={{0,0,.1f,1,0,0,{255,255,255,64}},{W,0,.1f,1,1,0,{255,255,255,64}},{W,H,.1f,1,1,1,{255,255,255,64}},{0,H,.1f,1,0,1,{255,255,255,64}}};
    const uint32_t ki[]={0,1,2,0,2,3};
    assert(gp_render_draw_material(&keyed_alpha,texture,keyed,4,ki,6,1,no_fog));
    assert(gp_render_end()&&gp_render_read_rgb(rgb,sizeof rgb));
    pixel(rgb,8,20,0,0,100);pixel(rgb,50,20,64,0,75);
    /* A following opaque draw must clear the keyed discard and blend state. */
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    const gp_render_material unkeyed={GP_BLEND_OFF,0,0,0};
    assert(gp_render_draw_material(&unkeyed,texture,keyed,4,ki,6,1,no_fog));
    assert(gp_render_end()&&gp_render_read_rgb(rgb,sizeof rgb));
    pixel(rgb,8,20,255,0,0);pixel(rgb,50,20,255,0,0);
    assert(gp_render_texture_release(texture));
    /* D3D flat shade uses the first triangle vertex, including after a
     * previous smooth draw with different corner colours. */
    const gp_render_material smooth={GP_BLEND_OFF,0,0,0,0,0};
    const gp_render_material flat={GP_BLEND_OFF,0,0,0,1,0};
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    coloured_triangle(&smooth);
    assert(gp_render_end()&&gp_render_read_rgb(rgb,sizeof rgb));
    const uint8_t *mixed=rgb+((size_t)12*W+20)*3;
    assert(mixed[0]<200&&mixed[1]>20&&mixed[2]>20);
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    coloured_triangle(&flat);
    assert(gp_render_end()&&gp_render_read_rgb(rgb,sizeof rgb));
    pixel(rgb,20,12,240,10,10);
    /* The same raw UVs and unequal reciprocal W choose different texels:
     * affine interpolation crosses U=0.5, perspective remains on red. */
    const uint8_t uv_texels[]={255,0,0,255,0,255,0,255};
    uint32_t uv_texture=gp_render_texture_rgba(2,1,uv_texels,sizeof uv_texels,1);
    assert(uv_texture);
    const gp_render_material perspective={GP_BLEND_OFF,0,0,0,0,0};
    const gp_render_material affine={GP_BLEND_OFF,0,0,0,0,1};
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    textured_triangle(&perspective,uv_texture);
    assert(gp_render_end()&&gp_render_read_rgb(rgb,sizeof rgb));
    pixel(rgb,38,14,255,0,0);
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    textured_triangle(&affine,uv_texture);
    assert(gp_render_end()&&gp_render_read_rgb(rgb,sizeof rgb));
    pixel(rgb,38,14,0,255,0);
    assert(gp_render_texture_release(uv_texture));
    gp_render_info info;assert(gp_render_get_info(&info)&&info.samples==samples&&info.submitted_packets==18&&info.draw_calls<=18);
    printf("Direct material pixels pass: depth, blend, keyed alpha, state reset, first-vertex flat shade, affine/perspective UV; samples=%u\n",samples);
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 0;
}
