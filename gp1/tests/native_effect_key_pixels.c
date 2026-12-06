#include "engine_texture.h"
#include "engine_material_resolve.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W=64,H=48,KEYED=100,OPAQUE=101,PAL=200,BMP=201 };
static uint8_t keyed_tex[32]={[0]=2,[2]=1,[6]=1,[12]=2,[16]=PAL,[20]=BMP};
static uint8_t opaque_tex[32]={[0]=2,[2]=1,[12]=2,[16]=PAL,[20]=BMP};
static const uint8_t palette[]={1,0,2,0,1,1,63,63,0,0};
static const uint8_t bitmap[]={1,0,2,0,1,0,2,0,0,0,0,0,0,1};
static int acquire(void *context,uint32_t handle,gp_engine_blob *out){
    (void)context;
    const uint8_t *data=NULL;size_t size=0;
    switch(handle){
    case KEYED:data=keyed_tex;size=sizeof keyed_tex;break;
    case OPAQUE:data=opaque_tex;size=sizeof opaque_tex;break;
    case PAL:data=palette;size=sizeof palette;break;
    case BMP:data=bitmap;size=sizeof bitmap;break;
    default:return 0;
    }
    *out=(gp_engine_blob){data,size,handle+0x1000,1};return 1;
}
static void release(void *context,uint32_t handle){(void)context;(void)handle;}
static void draw(uint32_t texture,const gp_render_material *material,float visibility,const uint8_t fog[3]){
    const gp_render_vertex v[]={
        {0,0,.5f,1,0,0,{255,255,255,127}},
        {W,0,.5f,1,1,0,{255,255,255,127}},
        {W,H,.5f,1,1,1,{255,255,255,127}},
        {0,H,.5f,1,0,1,{255,255,255,127}}};
    const uint32_t indices[]={0,1,2,0,2,3};
    assert(gp_render_draw_material(material,texture,v,4,indices,6,visibility,fog));
}
static void green_behind(void){
    const gp_render_vertex v[]={
        {0,0,.7f,1,0,0,{0,100,0,255}},{W,0,.7f,1,0,0,{0,100,0,255}},
        {W,H,.7f,1,0,0,{0,100,0,255}},{0,H,.7f,1,0,0,{0,100,0,255}}};
    const uint32_t indices[]={0,1,2,0,2,3};
    const gp_render_material opaque={GP_BLEND_OFF,1,1,0};
    const uint8_t fog[3]={0,0,0};
    assert(gp_render_draw_material(&opaque,0,v,4,indices,6,1,fog));
}
static void pixel(const uint8_t *rgb,int x,int red,int green,int blue){
    const uint8_t *p=rgb+((size_t)H/2*W+x)*3;
    if(abs((int)p[0]-red)>1||abs((int)p[1]-green)>1||abs((int)p[2]-blue)>1){
        fprintf(stderr,"effect key pixel x=%d: got %u,%u,%u expected %d,%d,%d\n",
            x,p[0],p[1],p[2],red,green,blue);abort();
    }
}
int main(void){
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    gp_render_options options={0,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Effect key pixels",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window&&gp_render_open(window));
    gp_engine_resources resources={0,acquire,release,NULL};
    gp_engine_textures *cache=gp_engine_textures_create(&resources);assert(cache);
    gp_engine_blob pal={palette,sizeof palette,0,1},bmp={bitmap,sizeof bitmap,0,1};
    gp_engine_texture_description d;gp_engine_image source={0};char error[256];
    assert(gp_engine_texture_describe(keyed_tex,sizeof keyed_tex,&d,error,sizeof error));
    assert(gp_engine_texture_decode(&d,&pal,&bmp,&source,error,sizeof error));
    assert(source.rgba[0]==4&&source.rgba[1]==4&&source.rgba[2]==252&&source.rgba[3]==0);
    gp_engine_image_free(&source); /* The canonical source decoder stays exact. */
    assert(gp_engine_texture_register(cache,KEYED,1,error,sizeof error));
    assert(gp_engine_texture_register(cache,OPAQUE,1,error,sizeof error));
    gp_engine_texture keyed,opaque;
    assert(gp_engine_texture_find_handle(cache,KEYED,&keyed));
    assert(gp_engine_texture_find_handle(cache,OPAQUE,&opaque));
    const uint32_t known=GP_MS_TEXTURE|GP_MS_Z_TEST|GP_MS_Z_WRITE|
        GP_MS_SRC_BLEND|GP_MS_DST_BLEND|GP_MS_ALPHA|GP_MS_STIPPLE|
        GP_MS_COLOR_KEY|GP_MS_SHADE;
    gp_engine_material_state state={.device_texture_token=17,.z_test=1,.z_write=1,
        .src_blend=2,.dst_blend=2,.alpha_enabled=1,.shade_mode=2,
        .known=known,.alpha_state_id=27};
    gp_render_material keyed_material,unkeyed_material;
    assert(gp_engine_material_resolve(&state,1,!!(keyed.flags&1),1,&keyed_material,error,sizeof error));
    assert(gp_engine_material_resolve(&state,1,!!(opaque.flags&1),1,&unkeyed_material,error,sizeof error));
    assert(keyed_material.cutout==1&&unkeyed_material.cutout==0);
    const float black[3]={0,0,0};uint8_t rgb[W*H*3];
    const uint8_t fog[3]={20,30,40};
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));draw(keyed.texture,&keyed_material,.5f,fog);
    assert(gp_render_end()&&gp_render_read_rgb(rgb,sizeof rgb));
    pixel(rgb,16,0,0,0);pixel(rgb,48,136,15,20);
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));draw(opaque.texture,&unkeyed_material,1.f,fog);
    assert(gp_render_end()&&gp_render_read_rgb(rgb,sizeof rgb));
    pixel(rgb,16,4,4,252);pixel(rgb,48,252,0,0);
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));draw(keyed.texture,&keyed_material,1.f,fog);green_behind();
    assert(gp_render_end()&&gp_render_read_rgb(rgb,sizeof rgb));
    pixel(rgb,16,0,100,0);pixel(rgb,48,252,0,0);
    gp_engine_textures_destroy(cache);gp_render_close();SDL_DestroyWindow(window);SDL_Quit();
    puts("PASS keyed blue contributes no colour, fog or depth under ONE/ONE; unkeyed blue and opaque texels remain visible");
}
