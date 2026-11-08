#include "../src/render/native_render.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const uint32_t indices[]={0,1,2};
static void frame(gp_render_phase phase,uint8_t *pixels){
    const float black[]={0,0,0};
    gp_render_vertex triangle[]={
        {0,0,.2f,1,0,0,{255,255,255,255}},
        {64,0,.2f,1,0,0,{255,255,255,255}},
        {64,64,.2f,1,0,0,{255,255,255,255}}};
    assert(gp_render_begin(phase,64,64,black));
    assert(gp_render_draw(phase==GP_RENDER_GAME?GP_RENDER_OPAQUE:GP_RENDER_UI,
                          0,triangle,3,indices,3));
    assert(gp_render_end());
    assert(gp_render_read_rgb(pixels,64*64*3));
    gp_render_present();
}
static unsigned partial(const uint8_t *pixels){
    unsigned count=0;
    for(size_t i=0;i<64*64*3;i+=3)if(pixels[i]>0&&pixels[i]<255)count++;
    return count;
}
int main(void){
    gp_render_options options={0,0,GP_RENDER_BILINEAR,1,0,1};
    assert(gp_render_configure(&options));
    if(SDL_Init(SDL_INIT_VIDEO))return 77;
    assert(gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("SMAA renderer integration",0,0,64,64,
        SDL_WINDOW_HIDDEN|SDL_WINDOW_OPENGL);
    if(!window){SDL_Quit();return 77;}
    assert(gp_render_open(window));
    uint8_t game1[64*64*3],game2[64*64*3],menu1[64*64*3],menu2[64*64*3];
    frame(GP_RENDER_GAME,game1);
    frame(GP_RENDER_FRONTEND,menu1);
    frame(GP_RENDER_FRONTEND,menu2);
    frame(GP_RENDER_GAME,game2);
    unsigned game_partial=partial(game1),menu_partial=partial(menu1);
    assert(game_partial>0 && menu_partial==0);
    assert(!memcmp(game1,game2,sizeof game1));
    assert(!memcmp(menu1,menu2,sizeof menu1));
    gp_render_info info;assert(gp_render_get_info(&info));
    assert(info.samples==0 && info.submitted_frames==4 && info.presented_frames==3);
    assert(info.frontend_skipped_presentations==1);
    assert(info.frontend_reused_frames>=1);
    printf("SMAA game/frontend/game: game partial=%u, menu partial=%u, frontend reused=%llu; %s\n",
        game_partial,menu_partial,(unsigned long long)info.frontend_reused_frames,info.renderer);
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 0;
}
