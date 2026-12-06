#ifndef GP_POLYGON_FIXTURE_H
#define GP_POLYGON_FIXTURE_H
#include "engine_polygon_variants.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *memory;
static gp_engine_view view;
static int active;
static int read_memory(void *context,uint32_t at,void *out,size_t size) {
    (void)context;if(at>0x640000 || size>0x640000-at)return 0;
    memcpy(out,memory+at,size);return 1;
}
static void word(uint32_t at,uint32_t value) {
    assert(at<=0x640000-4);for(unsigned i=0;i<4;i++)memory[at+i]=(uint8_t)(value>>(8*i));
}
static void half(uint32_t at,uint32_t value) {
    assert(at<=0x640000-2);for(unsigned i=0;i<2;i++)memory[at+i]=(uint8_t)(value>>(8*i));
}
static void point(unsigned i,int16_t x,int16_t y,int16_t z) {
    word(0x620000+i*32,(uint16_t)x|(uint32_t)(uint16_t)y<<16);
    word(0x620000+i*32+0x1a,(uint32_t)(uint16_t)z<<16);
}
static void polygon(unsigned count,unsigned palette_index) {
    word(0x53e000,0x600000);word(0x53e020,0x620000);word(0x53e008,256);
    half(0x600000,count);half(0x600002+4*count,palette_index);
    word(0x600500,0x610000);memory[0x600504]=(uint8_t)palette_index;
    for(unsigned i=0;i<count;i++) {
        half(0x600002+2*count+2*i,i);
        if(i<32)half(0x53dd30+i*2,16);
        word(0x610000+i*24,i+1<count?0x610000+(i+1)*24:0);
        word(0x610004+i*24,0x620000+i*32);word(0x610008+i*24,0x620000+((i+1)%count)*32);
        word(0x61000c+i*24,0x630000+i*12);word(0x610010+i*24,0x630000+((i+1)%count)*12);
        word(0x630008+i*12,1048576);
    }
}
static void fixture(void) {
    memory=calloc(1,0x640000);assert(memory);
    view=(gp_engine_view){read_memory,NULL,0x5419cc,160,120,0,0,0,1,1000};
    word(0x588afc,160);word(0x588b00,120);
    memory[view.palette+3]=63;memory[view.palette+4]=32;memory[view.palette+5]=17;
    word(0x579604,1);word(0x579608,128);
    polygon(3,1);point(0,10,-10,100);point(1,70,-10,200);point(2,10,-70,400);
}
int gp_native_engine_view(gp_engine_view *out){if(!active)return 0;*out=view;return 1;}
#endif

float gp_native_engine_depth_scale(void){return view.depth_scale;}
