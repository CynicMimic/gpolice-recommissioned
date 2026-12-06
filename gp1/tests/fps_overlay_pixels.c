#include "fps_overlay.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const float black[]={0,0,0};
static int width=640,height=480;
static unsigned verify_pixels(const gp_render_info *info,uint8_t *pixels) {
    assert(gp_render_read_rgb(pixels,(size_t)width*height*3));
    gp_fps_layout layout;assert(gp_fps_overlay_layout(info,0,&layout));unsigned lit=0;
    for(int y=0;y<height;y++)for(int x=0;x<width;x++) {
        const uint8_t *p=pixels+((size_t)y*width+x)*3;
        if(p[0] || p[1] || p[2]) {
            assert(p[0]==p[1] && p[1]==p[2]);
            assert(x>=layout.x-(int)layout.scale-1 && x<=layout.x+layout.width+(int)layout.scale);
            assert(y>=layout.y-(int)layout.scale-1 && y<=layout.y+layout.height+(int)layout.scale);++lit;
        }
    }
    assert(lit>30);return lit;
}
static void present(int gameplay) {
    gp_render_info before,after;assert(gp_render_get_info(&before));
    gp_render_present();assert(gp_render_get_info(&after));
    assert(after.presented_frames==before.presented_frames+1 && after.last_present_ns>=before.last_present_ns);
    assert(after.last_present_phase==(gameplay?GP_RENDER_GAME:GP_RENDER_FRONTEND));
    gp_fps_overlay_presented(&after,gameplay);
    gp_render_present();gp_render_info duplicate;assert(gp_render_get_info(&duplicate));
    assert(duplicate.presented_frames==after.presented_frames && duplicate.last_present_ns==after.last_present_ns &&
        duplicate.last_present_phase==after.last_present_phase);
    gp_fps_overlay_presented(&duplicate,gameplay);
}
int main(int argc,char **argv) {
    unsigned samples=argc>1?(unsigned)strtoul(argv[1],NULL,10):0;
    if(argc>3){width=atoi(argv[2]);height=atoi(argv[3]);assert(width>=640&&height>=480);}
    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    gp_render_options options={samples,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options) && gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Native FPS fixture",0,0,width,height,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window && gp_render_open(window));assert(gp_fps_overlay_configure(1,150,1));
    if(!gp_render_begin(GP_RENDER_GAME,640,480,black)) {
        assert(samples && strstr(gp_render_error(),"samples"));
        printf("unsupported exact sample count %u: %s\n",samples,gp_render_error());
        gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 77;
    }
    gp_render_info info;assert(gp_render_get_info(&info));
    assert(gp_fps_overlay_draw(&info,1,1,0));assert(gp_render_end());present(1);
    /* Sample real successful native presentations and monotonic timestamps.
     * The fixture's small pacing delay is not an FPS value supplied to code. */
    for(unsigned i=0;i<120 && !gp_fps_overlay_diagnostics().ready;i++) {
        SDL_Delay(16);assert(gp_render_begin(GP_RENDER_GAME,640,480,black));
        assert(gp_render_get_info(&info));assert(gp_fps_overlay_draw(&info,1,1,0));
        assert(gp_render_end());present(1);
    }
    gp_fps_diagnostics d=gp_fps_overlay_diagnostics();assert(d.ready && d.fps_tenths>0);
    assert(gp_render_begin(GP_RENDER_GAME,640,480,black));assert(gp_render_get_info(&info));
    assert(gp_fps_overlay_draw(&info,1,1,0));assert(gp_render_end());
    uint8_t *pixels=malloc((size_t)width*height*3);assert(pixels);
    unsigned lit=verify_pixels(&info,pixels);assert(!gp_fps_overlay_diagnostics().layout.bitmap);present(1);
    /* A different logical viewport produces the same physical glyph size. */
    assert(gp_render_begin(GP_RENDER_GAME,960,720,black));assert(gp_render_get_info(&info));
    assert(gp_fps_overlay_draw(&info,1,1,0));assert(gp_render_end());
    unsigned vector_lit=verify_pixels(&info,pixels);assert(gp_fps_overlay_diagnostics().layout.height==24);present(1);
    uint64_t draws=gp_fps_overlay_diagnostics().drawn_frames;
    assert(gp_render_begin(GP_RENDER_GAME,640,480,black));assert(gp_render_get_info(&info));
    assert(gp_fps_overlay_draw(&info,1,0,0) && gp_render_end());
    assert(gp_render_read_rgb(pixels,(size_t)width*height*3));for(size_t i=0;i<(size_t)width*height*3;i++)assert(!pixels[i]);
    present(1);assert(gp_fps_overlay_diagnostics().drawn_frames==draws && gp_fps_overlay_diagnostics().ready);
    /* Disabled overlay performs no drawing and resets measurement. */
    assert(gp_fps_overlay_configure(0,150,1));
    assert(gp_render_begin(GP_RENDER_GAME,640,480,black));assert(gp_render_get_info(&info));
    assert(gp_fps_overlay_draw(&info,1,1,0) && gp_render_end());
    assert(gp_render_read_rgb(pixels,(size_t)width*height*3));for(size_t i=0;i<(size_t)width*height*3;i++)assert(!pixels[i]);
    present(1);assert(!gp_fps_overlay_diagnostics().ready);
    /* Phase belongs to the successfully presented frame, not a future frame
     * begun or submitted since. Root uses this metadata to exclude frontend. */
    assert(gp_fps_overlay_configure(1,150,1));assert(gp_render_get_info(&info));
    uint64_t previous_frames=info.presented_frames;assert(info.last_present_phase==GP_RENDER_GAME);
    assert(gp_render_begin(GP_RENDER_FRONTEND,640,480,black));assert(gp_render_get_info(&info));
    assert(info.last_present_phase==GP_RENDER_GAME && info.presented_frames==previous_frames);
    assert(gp_fps_overlay_draw(&info,0,1,0) && gp_render_end());assert(gp_render_get_info(&info));
    assert(info.last_present_phase==GP_RENDER_GAME && info.presented_frames==previous_frames);
    assert(gp_render_read_rgb(pixels,(size_t)width*height*3));for(size_t i=0;i<(size_t)width*height*3;i++)assert(!pixels[i]);
    present(0);assert(!gp_fps_overlay_diagnostics().tracking);
    assert(gp_render_begin(GP_RENDER_GAME,640,480,black));assert(gp_render_get_info(&info));
    assert(info.last_present_phase==GP_RENDER_FRONTEND);assert(gp_fps_overlay_draw(&info,1,1,0) && gp_render_end());
    present(1);assert(gp_fps_overlay_diagnostics().tracking && !gp_fps_overlay_diagnostics().ready);
    assert(gp_render_get_info(&info));
    printf("Native FPS pixels: %s; samples=%u lit=%u scaled_logical_lit=%u presented=%llu monotonic_ns=%llu renderer=%s\n",
        d.label,samples,lit,vector_lit,(unsigned long long)info.presented_frames,(unsigned long long)info.last_present_ns,info.renderer);
    free(pixels);gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 0;
}
