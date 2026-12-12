#include "movie_frame.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <dlfcn.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t memory[0x900000];
static uint8_t presented[160*120*3];
/* Inspect the actual default framebuffer handed to SDL, not the renderer's
 * source FBO (which deliberately retains hidden startup artwork). */
void SDL_GL_SwapWindow(SDL_Window *window){
    void (*bind)(GLenum,GLuint)=SDL_GL_GetProcAddress("glBindFramebuffer");
    void (*read_buffer)(GLenum)=SDL_GL_GetProcAddress("glReadBuffer");
    void (*read_pixels)(GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,void*)=SDL_GL_GetProcAddress("glReadPixels");
    void (*swap)(SDL_Window*)=dlsym(RTLD_NEXT,"SDL_GL_SwapWindow");assert(swap);
    bind(GL_READ_FRAMEBUFFER,0);read_buffer(GL_BACK);
    read_pixels(0,0,160,120,GL_RGB,GL_UNSIGNED_BYTE,presented);swap(window);
}
static void expect_presented(const uint8_t rgb[3]){
    for(size_t i=0;i<160*120;i++)assert(!memcmp(presented+i*3,rgb,3));
}
static void frontend_red(void){
    const float red[3]={1,0,0};assert(gp_render_begin(GP_RENDER_FRONTEND,160,120,red));
    assert(gp_render_end());gp_render_present();
}
int gp_native_session_enabled(void){return 1;}
int gp_native_engine_active(void){return 0;}
static int read_memory(void *unused,uint32_t a,void *out,size_t size){(void)unused;if(a>sizeof memory||size>sizeof memory-a)return 0;memcpy(out,memory+a,size);return 1;}
static int write_memory(void *unused,uint32_t a,const void *data,size_t size){(void)unused;if(a>sizeof memory||size>sizeof memory-a)return 0;memcpy(memory+a,data,size);return 1;}
static void word(uint32_t a,uint32_t v){for(unsigned i=0;i<4;i++)memory[a+i]=(uint8_t)(v>>(i*8));}
static void entry(uint32_t a,uint32_t eax,uint32_t edx){uint32_t result;assert(gp_native_movie_entry(a,eax,edx,&result));}
int main(int argc,char **argv){
    /* The swap override reads each presentation; with the render thread it
     * runs there, and no frame ahead makes it finish before present returns. */
    assert(setenv("GP_RENDER_THREAD_AHEAD","0",1)==0);
    unsigned samples=argc>1?(unsigned)strtoul(argv[1],NULL,10):0;assert(SDL_Init(SDL_INIT_VIDEO)==0);
    gp_render_options options={samples,0,GP_RENDER_NEAREST,1,0};assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Native original-movie presentation fixture",0,0,160,120,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(window&&gp_render_open(window));
    const uint8_t black_rgb[3]={0},red_rgb[3]={255,0,0};
    gp_render_startup(1);gp_render_present();expect_presented(black_rgb);
    frontend_red();expect_presented(black_rgb);
    const float black[3]={0};if(!gp_render_begin(GP_RENDER_GAME,160,120,black)){assert(samples&&strstr(gp_render_error(),"samples"));gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 77;}assert(gp_render_end());
    gp_oem_memory binding={NULL,read_memory,write_memory,NULL};assert(gp_native_movie_attach(&binding,1));assert(!gp_native_movie_attach(&binding,1));
    entry(0x4abe5c,0,0);assert(gp_native_movie_active());
    word(0x52a65c,0x2000);word(0x2000+0x2568,20|(15u<<16));entry(0x4d8920,0,0);
    const uint32_t y=0x10000,cb=y+320*240,cr=cb+320*240/4;word(0x100e,y);word(0x1012,cb);word(0x1016,cr);
    for(unsigned pass=0;pass<3;pass++){
        uint8_t yy=(uint8_t)(64+pass*48),u=(uint8_t)(96+pass*24),v=(uint8_t)(200-pass*50);
        memset(memory+y,yy,320*240);memset(memory+cb,u,320*240/4);memset(memory+cr,v,320*240/4);memory[0x1000]=0xa7;
        entry(0x4d8b28,0x1000,pass+1);assert(memory[0x1000]==0xa6);
        uint8_t rgb[160*120*3],small_y[4]={yy,yy,yy,yy},expected[16];assert(gp_render_read_rgb(rgb,sizeof rgb));
        assert(gp_movie_frame_rgba(small_y,4,&u,1,&v,1,2,2,expected,sizeof expected));
        expect_presented(expected);
        for(size_t i=0;i<160*120;i++)assert(!memcmp(rgb+i*3,expected,3));
        gp_render_info before,after;assert(gp_render_get_info(&before));assert(!before.samples&&before.logical_width==640&&before.logical_height==480);
        gp_render_present();assert(gp_render_get_info(&after));assert(before.presented_frames==after.presented_frames&&before.last_present_ns==after.last_present_ns);
    }
    entry(0x4ac528,0,0);assert(!gp_native_movie_active());
    frontend_red();expect_presented(black_rgb); /* Between startup movies. */
    gp_render_startup(0);frontend_red();expect_presented(red_rgb);
    gp_native_movie_detach();assert(gp_native_movie_attach(&binding,0));entry(0x4abe5c,0,0);entry(0x4d8920,0,0);entry(0x4d8b28,0x1000,99);entry(0x4ac528,0,0);gp_native_movie_detach();
    frontend_red();expect_presented(red_rgb); /* Later movies do not rearm boot. */
    gp_render_startup(1);frontend_red();expect_presented(black_rgb);
    gp_render_startup(0);frontend_red();expect_presented(red_rgb); /* No intros. */
    for(unsigned a=0;a<4;a++)assert(memory[0x801790+a]==0&&memory[0x526838+a]==0&&memory[0x57f3f8+a]==0);
    uint8_t rgba[16]={0};uint32_t texture=gp_render_texture_rgba(2,2,rgba,sizeof rgba,1);assert(texture);
    assert(!gp_render_texture_update_rgba(texture,2,2,rgba,15));assert(!gp_render_texture_update_rgba(texture,1,4,rgba,16));
    assert(gp_render_texture_release(texture));assert(!gp_render_texture_update_rgba(texture,2,2,rgba,16));
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();puts("Native decoded movie frame ownership, original plane order, RGB8 pixels, update/replay and no legacy objects passed");return 0;
}
