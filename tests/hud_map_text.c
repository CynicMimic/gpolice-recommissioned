#include "render/hud_text.h"
#include "render/map_text.h"
#include "render/engine_geometry.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t memory[0x600000],coverage[256][512];
static gp_engine_view view;
static gp_render_phase phase=GP_RENDER_GAME;
static int active=1;static unsigned rectangles,lines,sprites;
static gp_render_vertex first_line[2],first_rectangle[4];
static gp_engine_sprite captured[32];
static void word(uint32_t a,uint32_t x){memcpy(memory+a,&x,4);}
static void half(uint32_t a,uint16_t x){memcpy(memory+a,&x,2);}
static int reader(void *ctx,uint32_t a,void *out,size_t n){assert(!ctx);if(a>sizeof memory||n>sizeof memory-a)return 0;memcpy(out,memory+a,n);return 1;}
int gp_native_engine_view(gp_engine_view *out){if(!active)return 0;*out=view;return 1;}
int gp_native_engine_phase(gp_render_phase *out){if(!active)return 0;*out=phase;return 1;}
int gp_render_lines(gp_render_class type,const gp_render_vertex *v,size_t count){
    assert(type==GP_RENDER_UI&&count&&count%2==0&&count<=1024);
    if(!lines)memcpy(first_line,v,sizeof first_line);
    for(size_t i=0;i<count;++i)assert(v[i].depth==1&&v[i].reciprocal_w==1);
    lines+=(unsigned)count/2;return 1;
}
int gp_render_draw(gp_render_class type,uint32_t texture,const gp_render_vertex *v,size_t count,const uint32_t *indices,size_t n){
    const uint32_t expected[]={0,1,2,0,2,3};assert(type==GP_RENDER_UI&&!texture&&count==4&&n==6&&!memcmp(indices,expected,sizeof expected));
    if(!rectangles)memcpy(first_rectangle,v,sizeof first_rectangle);
    assert(v[0].x>=0&&v[0].y>=0&&v[2].x<512&&v[2].y<256);
    for(unsigned y=(unsigned)v[0].y;y<(unsigned)v[2].y;++y)for(unsigned x=(unsigned)v[0].x;x<(unsigned)v[2].x;++x){assert(!coverage[y][x]);coverage[y][x]=1;}
    ++rectangles;return 1;
}
int gp_native_engine_sprite_draw(uint32_t handle,const gp_engine_sprite *sprite){assert(handle==0x12345678&&sprites<32);captured[sprites++]=*sprite;return 1;}
const char *gp_render_error(void){return "unexpected GPU error";}
static void reset(void){rectangles=lines=sprites=0;memset(coverage,0,sizeof coverage);}
static int hud(const char *text,int x,int y){strcpy((char *)memory+0x1000,text);return gp_hud_text_entry(0x1000,(uint32_t)x,(uint32_t)y,0x112,0x2000);}
static int map(const char *text,int x,int y,int clipped){strcpy((char *)memory+0x1000,text);return gp_map_text_entry(0x1000,(uint32_t)x,(uint32_t)y,0x112,0x2000,clipped);}
int main(void){
    view=(gp_engine_view){reader,NULL,0,1920,1440,0,0,0,1,1000};
    word(0x5324ac,1);word(0x509c74,10);word(0x531938,1920);word(0x53193c,1440);word(0x509c60,1);word(0x579604,1);
    word(0x53e0b8,0x3000);word(0x300c,0x4000);half(0x4008,3);half(0x400c,5);
    word(0x2004,0x234);word(0x2008,0x356);
    gp_hud_text_configure(0,150);assert(!hud("A",10,20));gp_hud_text_configure(1,150);
    active=0;assert(!hud("A",10,20));active=1;phase=GP_RENDER_FRONTEND;assert(!hud("A",10,20));phase=GP_RENDER_GAME;
    word(0x53256c,1);assert(!hud("A",10,20));word(0x53256c,0);
    assert(hud("A",10,20)&&lines&&!rectangles);assert(first_line[0].rgba[0]==0x12&&first_line[0].rgba[1]==0x34&&first_line[0].rgba[2]==0x56&&first_line[0].rgba[3]==255);
    gp_render_vertex original[2];memcpy(original,first_line,sizeof original);unsigned original_lines=lines;reset();
    assert(hud("a",10,20)&&lines==original_lines&&!memcmp(original,first_line,sizeof original));
    reset();word(0x200c,1);assert(hud("AB",10,20)&&rectangles&&!lines&&first_rectangle[0].rgba[3]==128);
    reset();word(0x579604,0);assert(hud("AB",10,20)&&rectangles&&first_rectangle[0].rgba[3]==255);word(0x579604,1);
    reset();assert(!hud("A",-1,20)&&!rectangles&&!lines);assert(!hud("AB",1900,20)&&!rectangles&&!lines);
    memset(memory+0x1000,'A',256);assert(!gp_hud_text_entry(0x1000,0,0,0,0x2000)&&!rectangles&&!lines);
    assert(!gp_hud_text_entry(0xfffffff0,0,0,0,0x2000));
    word(0x509c74,2);assert(!hud("A",10,20));word(0x509c74,10);word(0x531938,640);assert(!hud("A",10,20));word(0x531938,1920);
    for(unsigned weight=50;weight<=300;weight+=50){gp_hud_text_configure(1,weight);reset();assert(hud("A",10,20)&&rectangles);}
    reset();gp_map_text_configure(1);half(0x531fa0,0);word(0x531f90,0x12345678);
    const uint8_t a[]={8,9,5,6},lower[]={20,21,4,5};memcpy(memory+0x50a308+('A'-32)*4,a,4);memcpy(memory+0x50a308+('a'-32)*4,lower,4);
    uint32_t width=0;assert(map("Aa ",10,20,0)&&sprites==2);
    assert(gp_map_text_width(0x1000,&width)&&width==(6+5+6)*2);
    assert(captured[0].source_x==8&&captured[0].source_y==9&&captured[0].source_width==5&&captured[0].source_height==7);
    assert(captured[0].x==10&&captured[0].y==20&&captured[0].width==10&&captured[0].height==14&&captured[0].rgba[3]==128);
    assert(captured[1].source_x==20&&captured[1].x==22&&captured[1].width==8);
    reset();half(0x531fa0,1);assert(map("A",10,20,0)&&sprites==1&&captured[0].source_x==16&&captured[0].source_width==10&&captured[0].width==20&&captured[0].height==28);
    assert(gp_map_text_width(0x1000,&width)&&width==24);
    reset();word(0x2000,0x45e510);assert(map("A",10,0,0)&&captured[0].y==72);
    reset();word(0x2000,0);assert(map("A",10,1430,0)&&captured[0].y==1410);
    reset();half(0x531fb6,10);half(0x531fb4,20);half(0x531f9e,30);half(0x531f9c,48);assert(map("AA",10,20,1)&&sprites==1);
    reset();assert(map("A",9,20,1)&&!sprites);assert(map("A",10,21,1)&&!sprites);
    assert(gp_map_scale_word(0xdeadbeef,0)==0x20000&&gp_map_scale_word(0xdeadbeef,1)==0x20000);
    word(0x53193c,2160);assert(gp_map_scale_word(7,1)==0x30000&&gp_map_scale_word(7,0)==0x20000);
    word(0x53193c,480);assert(!map("A",10,20,0)&&gp_map_scale_word(0x12345678,1)==0x12345678);
    word(0x53193c,1440);half(0x531fa0,2);assert(!map("A",10,20,0)&&!gp_map_text_width(0x1000,&width));half(0x531fa0,0);
    gp_map_text_configure(0);assert(!map("A",10,20,0)&&gp_map_scale_word(0x12345678,0)==0x12345678);
    puts("PASS: native HUD geometry/colour/alpha union/fallback boundaries and original map atlas/case/width/UV/scale/clip/header/footer");
}

int gp_render_lines_material(const gp_render_material *m,const gp_render_vertex *v,size_t n){
    assert(m->blend==GP_BLEND_ALPHA&&!m->depth_test&&m->ui_emission_gain==.20f);
    return gp_render_lines(GP_RENDER_UI,v,n);
}
int gp_render_draw_material(const gp_render_material *m,uint32_t t,const gp_render_vertex *v,size_t n,const uint32_t *ix,size_t ni,float vis,const uint8_t fog[3]){
    assert(m->blend==GP_BLEND_ALPHA&&!m->depth_test&&m->ui_emission_gain==.20f&&vis==1&&fog);
    return gp_render_draw(GP_RENDER_UI,t,v,n,ix,ni);
}
