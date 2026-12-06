#include "native_render.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W=320,H=240 };
static uint8_t sharp[W*H*3],image[W*H*3];
static void box(int x,int y,int width,int height,float depth,unsigned red,int hud){
    gp_render_vertex v[4]={{x,y,depth,1},{x+width,y,depth,1},{x+width,y+height,depth,1},{x,y+height,depth,1}};
    const uint32_t indices[]={0,1,2,0,2,3};
    const uint8_t fog[]={0,0,0};
    gp_render_material m={.blend=GP_BLEND_OFF,.depth_test=!hud,.depth_write=!hud};
    for(int i=0;i<4;i++){v[i].rgba[0]=red;v[i].rgba[1]=hud?255:0;v[i].rgba[3]=255;}
    assert(gp_render_draw_material(&m,0,v,4,indices,6,1,fog));
}
static void frame(int x,gp_shutter_pose *pose,uint8_t *out){
    const float black[]={0,0,0};
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    box(x,90,48,60,.5f,220,0);
    gp_render_shutter_pose(pose);
    assert(gp_render_bloom_world_end());
    box(104,108,24,24,0,0,1);
    assert(gp_render_end()&&gp_render_read_rgb(out,sizeof image));
}
static void run(unsigned samples,int smaa){
    gp_render_options options={.msaa=samples,.smaa=smaa,.anisotropy=1};
    assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Private shutter fixture",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window&&gp_render_open(window));
    gp_shutter_pose p={.basis={16384,0,0,0,16384,0,0,0,16384},.focal_x=320,.focal_y=320,
        .origin_x=160,.origin_y=120,.near_z=10,.far_z=1000,.player=1,.health=5001,.time_ms=1000};
    gp_render_shutter_enable(0);frame(104,&p,sharp);
    gp_render_shutter_enable(1);frame(104,&p,image);assert(!memcmp(sharp,image,sizeof image));
    p.time_ms+=16;frame(104,&p,image);assert(!memcmp(sharp,image,sizeof image));
    /* OEM flight renders auxiliary phase frames between complete worlds. */
    const float black[]={0,0,0};
    assert(gp_render_begin(GP_RENDER_FRONTEND,W,H,black)&&gp_render_end());
    p.time_ms+=16;frame(114,&p,image);
    /* With the eye stationary, a moving red object leaves a dim trail.
     * The green instrument covers precisely the same pixels every time. */
    assert(image[(120*W+129)*3]==220);
    unsigned flight_trail=image[(98*W+107)*3];
    assert(flight_trail>=10&&flight_trail<=80);
    assert(!memcmp(sharp+(120*W+105)*3,image+(120*W+105)*3,22*3));
    p.time_ms+=16;p.position[0]-=20;frame(124,&p,image);
    assert(image[(98*W+121)*3]>0&&image[(98*W+121)*3]<220);
    gp_render_shutter_enable(0);frame(124,&p,sharp);
    gp_render_shutter_enable(1);p.time_ms+=16;frame(124,&p,image);assert(!memcmp(sharp,image,sizeof image));
    p.time_ms+=16;frame(104,NULL,image);
    p.time_ms+=16;frame(124,&p,image);assert(!memcmp(sharp,image,sizeof image));
    p.time_ms+=500;frame(124,&p,image);assert(!memcmp(sharp,image,sizeof image));
    p.time_ms+=16;p.position[2]+=1048576;frame(124,&p,image);assert(!memcmp(sharp,image,sizeof image));
    gp_render_shutter_enable(0);gp_render_shutter_enable(1);
    p.time_ms+=16;frame(104,&p,image);p.health-=500;
    p.time_ms+=16;frame(114,&p,image);assert(image[(98*W+107)*3]>flight_trail);
    gp_render_close();SDL_DestroyWindow(window);
    printf("PASS samples=%u smaa=%d stationary, object, camera, HUD, toggle, pause, stall, cut and damage response\n",samples,smaa);
}
int main(int argc,char **argv){
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    unsigned samples=argc>1?atoi(argv[1]):0;int smaa=argc>2?atoi(argv[2]):0;
    run(samples,smaa);SDL_Quit();return 0;
}
