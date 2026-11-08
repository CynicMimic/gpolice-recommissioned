#define _POSIX_C_SOURCE 200809L
#include "render/frontend_art.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static unsigned uploaded,drawn,released,failed_upload,failed_draw;
static unsigned width,height;static uint8_t first[4];static gp_render_vertex last[4];
uint32_t gp_render_texture_rgba(int w,int h,const uint8_t *p,size_t bytes,int nearest) {
    assert(w>=640&&h>=480&&p&&bytes==(size_t)w*h*4&&!nearest);
    if(failed_upload)return 0;
    width=(unsigned)w;height=(unsigned)h;memcpy(first,p,4);return ++uploaded;
}
int gp_render_draw(gp_render_class kind,uint32_t texture,const gp_render_vertex *v,size_t count,const uint32_t *indices,size_t n) {
    assert(kind==GP_RENDER_UI&&texture&&count==4&&n==6);const uint32_t expected[]={0,1,2,0,2,3};assert(!memcmp(indices,expected,sizeof expected));
    if(failed_draw)return 0;
    memcpy(last,v,sizeof last);++drawn;return 1;
}
int gp_render_texture_release(uint32_t texture){assert(texture);++released;return 1;}
const char *gp_render_error(void){return "deliberate renderer failure";}
static void write_bytes(const char *path,const uint8_t *data,size_t count){FILE *f=fopen(path,"wb");assert(f&&fwrite(data,1,count,f)==count&&!fclose(f));}
int main(int argc,char **argv) {
    assert(argc==2);char error[256];unsigned w,h;
    gp_frontend_art *art=gp_frontend_art_load(argv[1],error,sizeof error);assert(art&&!error[0]&&!uploaded);
    unsigned ids[]={1422,1434,1454,6935,1464};
    for(unsigned i=0;i<5;++i) {
        assert(gp_frontend_art_dimensions(art,ids[i],&w,&h)&&w==(i?1448:1447)&&h==(i?1086:1087));
        assert(gp_frontend_art_draw(art,ids[i])==1&&uploaded==i+1&&width==w&&height==h&&first[3]==255);
        assert(last[0].x>=0&&last[0].y>=0&&last[2].x<=640&&last[2].y<=480);
        assert(fabsf((last[2].x-last[0].x)/(last[2].y-last[0].y)-(float)w/h)<.00001f);
        assert(last[0].u==0&&last[0].v==0&&last[2].u==1&&last[2].v==1);
        for(unsigned j=0;j<4;++j)for(unsigned c=0;c<4;++c)assert(last[j].rgba[c]==255);
        assert(gp_frontend_art_draw(art,ids[i])==1&&uploaded==i+1);
    }
    assert(drawn==10&&!gp_frontend_art_draw(art,1430));
    assert(!gp_frontend_art_dimensions(art,1430,&w,&h));
    assert(gp_frontend_art_dimensions(art,2037,&w,&h)&&w==1536&&h==1024);
    assert(!gp_frontend_art_loading_draw(art,0x514df4,640,480,640,480));
    assert(gp_frontend_art_loading_draw(art,0x51d2c4,640,480,640,480)==1);
    assert(uploaded==6&&first[3]==0&&last[0].u>0&&last[2].u<1);
    assert(fabsf((last[2].x-last[0].x)/(last[2].y-last[0].y)-1279.f/675)<.00001f);
    assert(last[0].y>=123&&last[2].y<=249&&last[0].x>185&&last[2].x<458);
    unsigned before=drawn;
    assert(gp_frontend_art_loading_draw(art,0x51d2d0,640,480,640,480)==1);
    assert(gp_frontend_art_loading_draw(art,0x51d2dc,640,480,640,480)==1&&drawn==before);
    assert(gp_frontend_art_loading_draw(art,0x51d2e8,640,480,640,480)==1&&uploaded==6);
    assert(last[0].y>=281&&last[2].y<=306&&last[0].x>=279&&last[2].x<=366);
    const int sizes[][4]={{3200,2000,2666,2000},{3200,2000,3200,2000},{1920,1080,1920,1080},{480,640,480,640}};
    for(unsigned j=0;j<4;j++){
        int lw=sizes[j][0],lh=sizes[j][1],pw=sizes[j][2],ph=sizes[j][3];
        assert(gp_frontend_art_loading_draw(art,0x51d2c4,lw,lh,pw,ph)==1);
        float pixel_w=(last[2].x-last[0].x)*pw/lw,pixel_h=(last[2].y-last[0].y)*ph/lh;
        assert(fabsf(pixel_w/pixel_h-1279.f/675)<.00001f);
        assert(last[0].x>=0&&last[2].x<=lw&&last[0].y>=0&&last[2].y<=lh);
    }
    assert(gp_frontend_art_loading_draw(art,0x51d2c4,0,480,640,480)==-1);
    failed_draw=1;assert(gp_frontend_art_draw(art,1422)==-1&&strstr(gp_frontend_art_error(art),"failure"));failed_draw=0;
    gp_frontend_art_release_gpu(art);assert(released==6);failed_upload=1;assert(gp_frontend_art_draw(art,1422)==-1);failed_upload=0;
    assert(gp_frontend_art_draw(art,1422)==1&&uploaded==7);gp_frontend_art_destroy(art);assert(released==7);
    /* Real master pack corruption/truncation never leaves a live GPU object. */
    FILE *f=fopen(argv[1],"rb");assert(f&&!fseek(f,0,SEEK_END));long size=ftell(f);assert(size>100);rewind(f);
    uint8_t *data=malloc((size_t)size+1);assert(data&&fread(data,1,(size_t)size,f)==(size_t)size&&!fclose(f));
    char temporary[]="/tmp/gp-master-art-XXXXXX";int fd=mkstemp(temporary);assert(fd>=0&&!close(fd));
    size_t lengths[]={0,7,11,12,31,(size_t)size-1};
    for(unsigned i=0;i<sizeof lengths/sizeof lengths[0];++i){write_bytes(temporary,data,lengths[i]);assert(!gp_frontend_art_load(temporary,error,sizeof error)&&error[0]);}
    /* Old four-master packs remain usable, with authentic loadout fallback. */
    size_t five_size=(size_t)size-20-1536u*1024u*4u;
    data[8]=5;write_bytes(temporary,data,five_size);
    art=gp_frontend_art_load(temporary,error,sizeof error);assert(art);
    assert(!gp_frontend_art_loading_draw(art,0x51d2c4,640,480,640,480));
    gp_frontend_art_destroy(art);
    size_t legacy_size=five_size-20-1448u*1086u*4u;
    data[8]=4;write_bytes(temporary,data,legacy_size);
    art=gp_frontend_art_load(temporary,error,sizeof error);assert(art);
    assert(gp_frontend_art_dimensions(art,6935,&w,&h));
    assert(!gp_frontend_art_dimensions(art,1464,&w,&h)&&!gp_frontend_art_draw(art,1464));
    gp_frontend_art_destroy(art);
    data[8]=7;write_bytes(temporary,data,(size_t)size);assert(!gp_frontend_art_load(temporary,error,sizeof error));
    data[8]=6;data[size-1]^=1;write_bytes(temporary,data,(size_t)size);assert(!gp_frontend_art_load(temporary,error,sizeof error));data[size-1]^=1;
    data[size]=1;write_bytes(temporary,data,(size_t)size+1);assert(!gp_frontend_art_load(temporary,error,sizeof error));
    data[40]^=1;write_bytes(temporary,data,(size_t)size);assert(!gp_frontend_art_load(temporary,error,sizeof error));data[40]^=1;
    data[12]^=1;write_bytes(temporary,data,(size_t)size);assert(!gp_frontend_art_load(temporary,error,sizeof error));
    assert(uploaded==7&&released==7&&!unlink(temporary));free(data);
    assert(!gp_frontend_original_id(NULL,0));
    puts("PASS: six original-sized masters, cropped loading layers and pixel-aspect geometry, direct native texture caching, aspect containment, original-only screens, lifecycle/recovery and corrupt/truncated-pack rejection");
}
