#include "engine_textured_variants.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *memory;
static size_t reads,scene_reads;static uint32_t deny_address;
static int read_memory(void *unused,uint32_t at,void *out,size_t size){
    (void)unused;reads++;if(at==0x53e000&&size==0x24)scene_reads++;
    if(at>0x700000||size>0x700000-at||
       (deny_address&&deny_address>=at&&deny_address<at+size))return 0;
    memcpy(out,memory+at,size);return 1;
}
static void put32(uint32_t at,uint32_t value){assert(at<=0x700000-4);
    for(unsigned i=0;i<4;i++)memory[at+i]=(uint8_t)(value>>(i*8));}
static void put16(uint32_t at,uint16_t value){assert(at<=0x700000-2);
    memory[at]=(uint8_t)value;memory[at+1]=(uint8_t)(value>>8);}
static gp_engine_view view={read_memory,NULL,0,160,120,0,0,0,1,1000};
static gp_engine_textured_variant decode(uint32_t entry){
    gp_engine_textured_variant out;char error[256];
    assert(gp_engine_decode_textured_variant(&view,entry,0x600500,&out,error,sizeof error));
    assert(!error[0]);return out;
}
static void invalid(uint32_t entry){
    gp_engine_textured_variant out,before;char error[256];
    memset(&out,0xa5,sizeof out);before=out;
    assert(!gp_engine_decode_textured_variant(&view,entry,0x600500,&out,error,sizeof error));
    assert(error[0]&&!memcmp(&out,&before,sizeof out));
}
static uint64_t seed=0x9e3779b97f4a7c15ull;
static uint32_t rnd(void){seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return (uint32_t)(seed>>16);}
int main(void){
    memory=calloc(1,0x700000);assert(memory);
    put32(0x53e000,0x600000);put32(0x53e020,0x620000);
    put16(0x600000,3);put16(0x600008,0);put16(0x60000a,1);put16(0x60000c,2);
    put16(0x600014,0);put16(0x600016,0);put16(0x600018,255);put16(0x60001a,0);
    put16(0x60001c,0);put16(0x60001e,255);
    put16(0x600504,2);put32(0x5429e0+2*72+0x44,3);
    put32(0x5429e0+2*72,0x640000);
    put32(0x5694d0+3*24+8,0x630000);
    put32(0x53e01c,17);put32(0x53e00c,95);put32(0x53e004,222);
    put32(0x579608,128);
    put32(0x620000,(uint16_t)-10|((uint32_t)(uint16_t)-10<<16));
    put32(0x620020,170|((uint32_t)(uint16_t)-10<<16));
    put32(0x620040,10|((uint32_t)(uint16_t)-140<<16));
    for(unsigned i=0;i<3;i++)put32(0x620000+i*32+0x1a,(uint32_t)(100+i*100)<<16);
    reads=0;gp_engine_textured_variant out=decode(0x499138);size_t scalar_reads=reads;
    assert(out.face.vertex_count==3&&out.face.index_count==3);
    assert(out.face.vertices[0].x==0&&out.face.vertices[0].y==10);
    assert(out.face.vertices[1].x==159&&out.face.vertices[2].y==119);
    assert(out.face.vertices[1].u==1.f&&out.face.vertices[2].v==1.f);
    gp_engine_textured_variant gpu;char gpu_error[256];memset(&gpu,0xa5,sizeof gpu);
    reads=scene_reads=0;assert(gp_engine_decode_textured_variant_for_gpu(&view,0x499138,0x600500,&gpu,gpu_error,sizeof gpu_error));
    assert(scene_reads==1&&reads+16==scalar_reads); /* Grouped scene, corner arrays and projected records. */
    assert(gpu.face.vertices[0].x==-10&&gpu.face.vertices[1].x==170&&gpu.face.vertices[2].y==140);
    for(unsigned i=0;i<3;i++){
        assert(gpu.face.vertices[i].u==out.face.vertices[i].u);
        assert(gpu.face.vertices[i].v==out.face.vertices[i].v);
        assert(gpu.face.vertices[i].depth==out.face.vertices[i].depth);
        assert(gpu.face.vertices[i].reciprocal_w==out.face.vertices[i].reciprocal_w);
    }
    /* Equal physical depth must be independent of each SHP's model units. */
    view.depth_scale=1.f/16.f;
    gp_engine_textured_variant scaled;
    assert(gp_engine_decode_textured_variant_for_gpu(&view,0x499138,0x600500,&scaled,gpu_error,sizeof gpu_error));
    assert(fabsf(scaled.face.vertices[0].reciprocal_w-.16f)<1e-7f);
    assert(decode(0x499138).face.vertices[0].reciprocal_w==out.face.vertices[0].reciprocal_w);
    view.depth_scale=0;
    gp_engine_textured_variant grouped=gpu;
    /* A protected padding byte between projected records prevents the bulk
     * read. The original checked per-corner reads still recover every vertex. */
    deny_address=0x62001f;
    assert(gp_engine_decode_textured_variant_for_gpu(&view,0x499138,0x600500,&gpu,gpu_error,sizeof gpu_error));
    assert(!memcmp(gpu.face.vertices,grouped.face.vertices,3*sizeof gpu.face.vertices[0]));
    assert(!memcmp(gpu.face.indices,grouped.face.indices,3*sizeof gpu.face.indices[0]));
    deny_address=0x53e008; /* An unused gap blocks the group, not scalar fields. */
    assert(gp_engine_decode_textured_variant_for_gpu(&view,0x499138,0x600500,&gpu,gpu_error,sizeof gpu_error));
    assert(!memcmp(gpu.face.vertices,grouped.face.vertices,3*sizeof gpu.face.vertices[0]));
    assert(!memcmp(gpu.face.indices,grouped.face.indices,3*sizeof gpu.face.indices[0]));
    deny_address=0;
    for(size_t i=3*sizeof gpu.face.vertices[0];i<sizeof gpu.face.vertices;i++)
        assert(((const uint8_t *)gpu.face.vertices)[i]==0xa5);
    for(size_t i=3*sizeof gpu.face.indices[0];i<sizeof gpu.face.indices;i++)
        assert(((const uint8_t *)gpu.face.indices)[i]==0xa5);
    const uint32_t denied[]={0x53e01c,0x53e020,0x600008,0x600014,0x620000};
    for(unsigned i=0;i<sizeof denied/sizeof denied[0];i++){
        gp_engine_textured_variant before=gpu;deny_address=denied[i];
        assert(!gp_engine_decode_textured_variant_for_gpu(&view,0x499138,0x600500,&gpu,gpu_error,sizeof gpu_error));
        assert(gpu_error[0]&&!memcmp(&gpu,&before,sizeof gpu));
    }
    deny_address=0;
    assert(out.face.vertices[0].rgba[0]==17&&out.face.vertices[0].rgba[1]==95&&
           out.face.vertices[0].rgba[2]==222&&out.face.vertices[0].rgba[3]==255);
    assert(out.legacy_texture_binding==0x630000&&out.resource_handle==0x640000&&
           out.texture_state_address==0x5694d0+3*24);
    out=decode(0x499608);assert(out.opacity==128&&out.face.vertices[0].rgba[3]==128);
    /* Shared 49BC80 keeps the same high-word depth but does not clamp XY. */
    out=decode(0x49b5e4);assert(out.fullbright&&out.face.vertices[0].x==-10&&
        out.face.vertices[1].x==170&&out.face.vertices[2].y==140);
    assert(out.face.vertices[0].rgba[0]==255&&out.face.vertices[0].rgba[3]==255);
    assert(gp_engine_decode_textured_variant_for_gpu(&view,0x49b5e4,0x600500,&gpu,gpu_error,sizeof gpu_error));
    assert(gpu.face.vertex_count==out.face.vertex_count&&gpu.face.index_count==out.face.index_count);
    assert(!memcmp(gpu.face.vertices,out.face.vertices,out.face.vertex_count*sizeof out.face.vertices[0]));
    assert(!memcmp(gpu.face.indices,out.face.indices,out.face.index_count*sizeof out.face.indices[0]));
    assert(gpu.resource_handle==out.resource_handle&&gpu.opacity==out.opacity&&gpu.fullbright==out.fullbright);
    out=decode(0x49b5f4);assert(out.face.vertices[0].rgba[3]==128);
    put16(0x600000,2);assert(!decode(0x499138).face.vertex_count);
    deny_address=0x53e020;assert(gp_engine_decode_textured_variant_for_gpu(&view,0x499138,0x600500,&gpu,gpu_error,sizeof gpu_error));
    assert(!gpu.face.vertex_count);deny_address=0;
    put16(0x600000,3);put32(0x5694d0+3*24+8,0);assert(!decode(0x499138).legacy_texture_binding);
    put32(0x5694d0+3*24+8,0x630000);put16(0x600008,65535);invalid(0x499138);
    put16(0x600008,0);put32(0x62001a,0);invalid(0x49b5e4);
    put32(0x62001a,100u<<16);put32(0x579608,256);invalid(0x49b5f4);
    put32(0x579608,128);invalid(0x496c30);
    /* Rewrite 3 stage A2 (11 December 2026): the direct decoder against the
     * checked GPU decoder on random faces, views and records. Both must accept
     * the same faces and give the same counted output. */
    size_t accepted=0,refused=0,short_faces=0;
    const uint32_t entries[]={0x499138,0x499608,0x49b5e4,0x49b5f4,0x496c30};
    for(unsigned n=0;n<200000;n++){
        const uint32_t polygon=0x601000+2*(rnd()%0x400),base=0x620000+32*(rnd()%8);
        const uint32_t count=rnd()%5?3+rnd()%6:rnd()%20;
        view.origin_x=(int)(rnd()%400)-200;view.origin_y=(int)(rnd()%400)-200;view.depth_bias=(int)(rnd()%200)-100;
        view.depth_scale=rnd()%3?(float)(rnd()%8192)/4096.f:0;
        view.near_depth=1+rnd()%4;view.far_depth=view.near_depth+1+rnd()%1200;
        put32(0x53e000,rnd()%50?polygon:0);put32(0x53e020,rnd()%50?base:0);
        put16(polygon,(uint16_t)count);
        for(uint32_t i=0;i<count&&i<20;i++){
            put16(polygon+2+count*2+i*2,(uint16_t)(rnd()%24));
            put16(polygon+8+count*4+i*4,(uint16_t)rnd());put16(polygon+10+count*4+i*4,(uint16_t)rnd());
        }
        for(uint32_t i=0;i<24;i++){
            put32(base+i*32,rnd());
            /* Mostly a depth inside the view's range; sometimes any word. */
            const int span=(int)(view.far_depth-view.near_depth);
            const uint32_t raw=rnd()%40?(uint32_t)((int)view.near_depth+(int)(rnd()%(uint32_t)(span+2))-view.depth_bias):rnd(),
                low=rnd()&0xffff;
            put32(base+i*32+0x1a,raw<<16|low);
        }
        /* A slot past the test memory (and past the image) refuses both ways. */
        const uint32_t slot=rnd()%8?rnd()%6:0x10000000u+rnd()%0x1000000u,record=0x5429e0+(rnd()%4)*72;
        put16(0x600504,(uint16_t)(rnd()%4));put32(record+0x44,slot);
        const uint32_t owner=rnd(),state=0x5694d0+(rnd()%6)*24+8,binding=rnd();
        put32(0x5429e0+(rnd()%4)*72,owner);put32(state,binding);
        put32(0x53e01c,rnd());put32(0x53e00c,rnd());put32(0x53e004,rnd());
        put32(0x579608,rnd()%8?rnd()%256:rnd());
        const uint32_t entry=entries[rnd()%5];
        static gp_engine_textured_variant a,b;char error[256];
        memset(&a,0x5a,sizeof a);memset(&b,0xa5,sizeof b);
        const int direct=gp_engine_decode_textured_variant_direct(&view,memory,entry,0x600500,&a);
        const int checked=gp_engine_decode_textured_variant_for_gpu(&view,entry,0x600500,&b,error,sizeof error);
        if(direct!=checked){fprintf(stderr,"case %u entry=%x direct=%d checked=%d error=%s count=%u polygon=%x base=%x\n",n,entry,direct,checked,error,count,polygon,base);}
        assert(direct==checked);
        if(!checked){refused++;continue;}
        accepted++;if(b.face.vertex_count<3)short_faces++;
        assert(a.face.vertex_count==b.face.vertex_count&&a.face.index_count==b.face.index_count);
        assert(a.resource_handle==b.resource_handle&&a.legacy_texture_binding==b.legacy_texture_binding);
        assert(a.texture_record_address==b.texture_record_address&&a.texture_state_address==b.texture_state_address);
        assert(a.opacity==b.opacity&&a.fullbright==b.fullbright);
        assert(!memcmp(a.face.vertices,b.face.vertices,b.face.vertex_count*sizeof b.face.vertices[0]));
        assert(!memcmp(a.face.indices,b.face.indices,b.face.index_count*sizeof b.face.indices[0]));
    }
    printf("Direct decoder: %zu random faces equal to the checked decoder (%zu with under three corners), %zu refused by both\n",
           accepted,short_faces,refused);fflush(stdout);
    assert(accepted>50000&&refused>10000&&short_faces>1000);
    free(memory);puts("Native textured variants: four source geometry paths and strict bounds passed");return 0;
}
