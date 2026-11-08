#include "native_session.h"
#include "engine_live_material.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t memory[0x900000];static unsigned installers;
static int read_memory(void *context,uint32_t address,void *out,size_t size){(void)context;if(address>sizeof memory || size>sizeof memory-address)return 0;memcpy(out,memory+address,size);return 1;}
static int write_memory(void *context,uint32_t address,const void *data,size_t size){(void)context;if(address>sizeof memory || size>sizeof memory-address)return 0;memcpy(memory+address,data,size);return 1;}
static void word(uint32_t address,uint32_t value){for(unsigned i=0;i<4;i++)memory[address+i]=(uint8_t)(value>>(i*8));}
static uint32_t value(uint32_t address){uint8_t *b=memory+address;return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;}
static uint32_t call_engine(void *context,uint32_t entry,uint32_t argument){(void)context;(void)argument;assert(entry==0x493d28);installers++;return 0;}
static uint32_t entry(uint32_t address,uint32_t eax,uint32_t edx){uint32_t result=0;assert(gp_native_session_entry(address,eax,edx,8,0,&result));return result;}
int main(int argc,char **argv){
    unsigned samples=argc>1?(unsigned)strtoul(argv[1],NULL,10):0;assert(SDL_Init(SDL_INIT_VIDEO)==0);
    gp_render_options options={samples,0,GP_RENDER_NEAREST,1,0};assert(gp_render_configure(&options));assert(gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Native session lifecycle fixture",0,0,160,120,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(window&&gp_render_open(window));
    const float black[3]={0};if(!gp_render_begin(GP_RENDER_GAME,160,120,black)){assert(samples&&strstr(gp_render_error(),"samples"));printf("unsupported exact sample count %u\n",samples);gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 77;}assert(gp_render_end());
    gp_oem_memory binding={NULL,read_memory,write_memory,call_engine};gp_native_session_options setup={800,600,1,32767};
    assert(gp_native_session_attach(&binding,&setup));assert(!gp_native_session_attach(&binding,&setup));
    word(0x53e0b4,0x53e09c);word(0x53e0b8,0x53e084);word(0x52575c,1);
    assert(entry(0x4afab0,0x1000,0)==0&&value(0x1000)==0);
    assert(entry(0x4afb94,0x1234,0)==0&&value(0x588000)==0x1234);
    assert(entry(0x469eb8,0,0)==0&&installers==1&&value(0x588b90)==9);
    assert(entry(0x4afdbc,160,120)==0);entry(0x494068,0,0);
    assert(value(0x53e09c)==160&&value(0x53e0a0)==120&&value(0x5429d0)==80&&value(0x5429d4)==60);
    assert(value(0x579608)==127&&value(0x579604)==1&&value(0x52575c)==0);
    entry(0x4949d4,0x1100,0);assert(value(0x1100)==0x217f&&value(0x1104)==8);
    assert(value(0x1108)==4&&value(0x1118)==1);
    assert(value(0x1138)==16u*1024u*1024u); /* Original Extreme menu and asset threshold. */
    assert(value(0x1114)==0&&value(0x1140)==0); /* Filtering and AA stay INI-owned. */
    word(0x1200,0xa00);word(0x120c,0);word(0x122c,0x112233);entry(0x494a18,0x1200,0);
    assert(value(0x579604)==0&&value(0x579624)==0x112233&&value(0x579608)==127);
    word(0x1200,0x400);word(0x1210,999);entry(0x494a18,0x1200,0);assert(value(0x579608)==255);
    memory[0x5419cc+3]=17;memory[0x5419cc+4]=33;memory[0x5419cc+5]=62;
    entry(0x494e00,1,0);assert(!gp_native_engine_active());uint8_t rgb[160*120*3];assert(gp_render_read_rgb(rgb,sizeof rgb));assert(rgb[0]==68&&rgb[1]==132&&rgb[2]==248);
    entry(0x4b02a4,0,0);gp_render_info before,after;assert(gp_render_get_info(&before));entry(0x4b02a4,0,0);assert(gp_render_get_info(&after));assert(before.presented_frames==after.presented_frames);
    entry(0x494d84,0,0);gp_render_phase phase;assert(gp_native_engine_phase(&phase)&&phase==GP_RENDER_FRONTEND);entry(0x494dc0,0,0);
    /* 494D84 calls 4A09D0 for each new frame. A mode changed while no
     * frame is open must affect the very next state packet/cache mirror. */
    word(0x579600,4);entry(0x494d84,0,0);
    assert(gp_native_material_owner()->state.src_blend==value(0x5429b8));
    assert(gp_native_material_owner()->state.dst_blend==value(0x5429bc));
    assert((value(0x57963c)&0xc00)==0x800);entry(0x494dc0,0,0);
    word(0x579600,2);entry(0x494d84,0,0);
    assert(gp_native_material_owner()->state.src_blend==value(0x5429c0));
    assert(gp_native_material_owner()->state.dst_blend==value(0x5429c4));
    assert((value(0x57963c)&0xc00)==0x400);entry(0x494dc0,0,0);
    uint32_t width=640,height=480;gp_native_session_dimensions(&width,&height,0x469ddc);assert(width==640&&height==480);
    gp_native_session_dimensions(&width,&height,0x46a1b6);assert(width==640&&height==480);
    gp_native_session_mode_event(0x457e33,0); /* OEM game mode zero must still be eligible. */
    gp_native_session_dimensions(&width,&height,0x46a1b6);assert(width==800&&height==600);
    width=640;height=480;gp_native_session_dimensions(&width,&height,0x46a349);assert(width==800&&height==600);
    gp_native_session_mode_event(0x42848e,3); /* Frontend can retain game index three. */
    width=640;height=480;gp_native_session_dimensions(&width,&height,0x46a1b6);assert(width==640&&height==480);
    word(0x5324ac,1);
    entry(0x494d84,0,0);assert(gp_native_engine_phase(&phase)&&phase==GP_RENDER_FRONTEND);entry(0x494dc0,0,0);
    gp_native_session_mode_event(0x457e33,3);
    entry(0x494d84,0,0);assert(gp_native_engine_phase(&phase)&&phase==GP_RENDER_GAME);entry(0x494dc0,0,0);
    entry(0x4a1e50,0,0);entry(0x4a202c,0,0);entry(0x4a1e10,0,0);entry(0x493ccc,0,0);assert(value(0x5429d8)==0);
    /* DirectX pointers remain zero throughout native initialization/frames. */
    for(uint32_t a=0x588004;a<=0x58801c;a+=4)assert(value(a)==0);
    for(uint32_t a=0x5796a8;a<=0x5796b4;a+=4)assert(value(a)==0);
    gp_native_session_detach();assert(!gp_native_session_enabled());uint32_t ignored;assert(!gp_native_session_entry(0x494068,0,0,0,0,&ignored));
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();puts("native session lifecycle passed; original installer call is a bounded mock");return 0;
}
