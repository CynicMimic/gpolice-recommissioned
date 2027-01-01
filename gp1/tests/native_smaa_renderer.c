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
/* Where the pass runs (docs/NATIVE-SMAA.md#hud-last): 64 x 64, one white
 * triangle in each of three bands, for the world, the cockpit and the HUD. */
enum {WORLD=1,COCKPIT=2,HUD=4,END=8};
static void band(int y,int depth){
    const float t=(float)y;
    gp_render_vertex v[]={{4,t,.2f,1,0,0,{255,255,255,255}},{60,t,.2f,1,0,0,{255,255,255,255}},{60,t+18,.2f,1,0,0,{255,255,255,255}}};
    gp_render_material m={.blend=GP_BLEND_OFF,.depth_test=depth,.depth_write=depth};
    static const uint8_t no_fog[3]={0,0,0};
    assert(gp_render_draw_material(&m,0,v,3,indices,3,1,no_fog));
}
static void layered(int parts,unsigned smoothed[3],uint8_t *pixels){
    const float black[]={0,0,0};
    assert(gp_render_begin(GP_RENDER_GAME,64,64,black));
    if(parts&WORLD)band(1,1);
    if(parts&END)assert(gp_render_bloom_world_end());
    if(parts&COCKPIT){assert(gp_render_smaa_cockpit(1));band(22,0);assert(gp_render_smaa_cockpit(0));}
    if(parts&HUD)band(43,0);
    assert(gp_render_end());assert(gp_render_read_rgb(pixels,64*64*3));gp_render_present();
    memset(smoothed,0,3*sizeof *smoothed);
    /* read_rgb returns the top row first */
    for(int y=0;y<64;y++)for(int x=0;x<64;x++){uint8_t c=pixels[3*(y*64+x)];if(c>0&&c<255)smoothed[y<21?0:y<42?1:2]++;}
}
static void order(void){
    uint8_t a[64*64*3],b[64*64*3];unsigned n[3];
    layered(WORLD|END|COCKPIT|HUD,n,a);printf("world, cockpit, HUD: %u %u %u smoothed pixels\n",n[0],n[1],n[2]);
    assert(n[0]&&n[1]&&!n[2]);
    layered(WORLD|END|COCKPIT|HUD,n,b);assert(!memcmp(a,b,sizeof a)); /* the two textures change places */
    layered(WORLD|END|HUD,n,a);assert(n[0]&&!n[1]&&!n[2]);       /* no cockpit: the HUD's first draw runs it */
    layered(WORLD|END|COCKPIT,n,a);assert(n[0]&&n[1]&&!n[2]);
    layered(WORLD|END,n,a);assert(n[0]&&!n[1]&&!n[2]);           /* nothing after the world: the frame's end does */
    layered(END|HUD,n,a);assert(!n[0]&&!n[1]&&!n[2]);
    layered(WORLD|HUD,n,a);assert(n[0]&&n[2]);                   /* no world end: the whole picture, as before */
    layered(WORLD|COCKPIT|HUD,n,a);assert(n[0]&&n[1]&&n[2]);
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
    order();
    gp_render_bloom_set_enabled(1);options.bloom_strength=100;assert(gp_render_update(&options));order(); /* with the emission target attached */
    gp_render_close();SDL_DestroyWindow(window);SDL_Quit();return 0;
}
