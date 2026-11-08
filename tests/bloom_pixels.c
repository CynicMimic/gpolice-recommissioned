#include "native_render.h"
#include "bloom_catalog.h"
#include "bloom_catalog_fixture.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static const int W=640,H=480;
static uint32_t smoke_texture;
static uint32_t input_window;
static void key_event(unsigned repeat,unsigned other_window){
    SDL_Event e;SDL_zero(e);e.type=SDL_KEYDOWN;e.key.windowID=input_window+other_window;
    e.key.keysym.scancode=SDL_SCANCODE_G;e.key.repeat=(Uint8)repeat;assert(SDL_PushEvent(&e)==1);
    if(!repeat){e.type=SDL_KEYUP;assert(SDL_PushEvent(&e)==1);}
}
static void focus_event(int focused){
    SDL_Event e;SDL_zero(e);e.type=SDL_WINDOWEVENT;e.window.windowID=input_window;
    e.window.event=focused?SDL_WINDOWEVENT_FOCUS_GAINED:SDL_WINDOWEVENT_FOCUS_LOST;
    assert(SDL_PushEvent(&e)==1);
}

static float plain_emission;
static uint8_t before[640*480*3],after[640*480*3];
static void box(float x,float y,float w,float h,float z,uint32_t texture,gp_render_blend_mode blend,int cutout,int alpha,float visibility,unsigned red,unsigned green,unsigned blue){
    gp_render_vertex v[4]={{x,y,z,1,0,0,{0}},{x+w,y,z,1,1,0,{0}},{x+w,y+h,z,1,1,1,{0}},{x,y+h,z,1,0,1,{0}}};
    for(int i=0;i<4;i++){v[i].rgba[0]=red;v[i].rgba[1]=green;v[i].rgba[2]=blue;v[i].rgba[3]=alpha;}
    gp_render_material m={blend,1,blend==GP_BLEND_OFF,cutout};
    if(!texture&&red)m.emission_gain=plain_emission;
    const uint32_t idx[]={0,1,2,0,2,3};const uint8_t fog[]={90,90,90};
    assert(gp_render_draw_material(&m,texture,v,4,idx,6,visibility,fog));
}
static void scene(uint32_t light,int on,int occluder,int smoke,float visibility,int hud,int unknown){
    setenv("GP_BLOOM",on?"1":"0",1);const float black[3]={0};assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    if(occluder==1)box(280,180,80,80,.1f,0,GP_BLEND_OFF,0,255,1,0,0,0);
    box(310,210,20,20,.5f,unknown?0:light,GP_BLEND_OFF,0,255,visibility,255,128,0);
    if(occluder==2)box(280,180,80,80,.1f,0,GP_BLEND_OFF,0,255,1,0,0,0);
    if(smoke)box(280,180,80,80,.2f,smoke_texture,GP_BLEND_ALPHA,0,128,1,0,0,0);
    assert(gp_render_bloom_world_end());
    if(hud)box(280,180,80,80,.1f,0,GP_BLEND_OFF,0,255,1,25,30,35);
    assert(gp_render_end());assert(gp_render_read_rgb(on?after:before,sizeof after));
}
static unsigned extra(void){unsigned sum=0;for(int y=200;y<240;y++)for(int x=300;x<340;x++)if(x<310||x>=330||y<210||y>=230){int i=(y*W+x)*3;sum+=after[i]>before[i]?after[i]-before[i]:0;}return sum;}
/* Optional owned OEM fixtures, supplied by scripts/audit_bloom_assets.py.
 * Each record has independently chosen positive/negative texel probes. */
static void source_fixtures(int smaa){
    const char *path=getenv("GP_BLOOM_AUDIT_FIXTURES");if(!path)return;
    FILE *f=fopen(path,"rb");assert(f);unsigned count;assert(fread(&count,4,1,f)==1&&count<64);
    for(unsigned k=0;k<count;k++){
        uint32_t h[5];assert(fread(h,4,5,f)==5);unsigned id=h[0],w=h[1],height=h[2],positive=h[3],negative=h[4];
        size_t pixels=(size_t)w*height,bytes=pixels*4;assert(w&&height&&pixels<=16384&&positive<pixels);
        uint8_t *rgba=malloc(bytes),*mask=malloc(pixels);assert(rgba&&mask&&fread(rgba,1,bytes,f)==bytes);
        const gp_bloom_asset *e=gp_bloom_match(w,height,rgba,bytes);assert(e);
        for(size_t i=0;i<pixels;i++)mask[i]=e->mask<0?255:((gp_bloom_masks[e->mask+i/8]>>(i%8))&1)*255;
        assert(mask[positive]);if(negative<pixels)assert(!mask[negative]);
        /* Verify source palettes and the runtime zero-to-four palette variant. */
        for(size_t i=0;i<bytes;i++)if((i&3)!=3&&!rgba[i])rgba[i]=4;
        assert(gp_bloom_match(w,height,rgba,bytes)==e);
        uint32_t texture=gp_render_texture_rgba(w,height,rgba,bytes,1);assert(texture&&gp_render_texture_emission(texture,e->gain,mask,pixels));
        for(int on=0;on<=1;on++){
            setenv("GP_BLOOM",on?"1":"0",1);const float black[3]={0};assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
            box(240,160,160,160,.5f,texture,GP_BLEND_OFF,0,255,1,255,255,255);
            assert(gp_render_bloom_world_end()&&gp_render_end()&&gp_render_read_rgb(on?after:before,sizeof after));
        }
        int64_t added=0;for(size_t i=0;i<sizeof after;i++){if(!smaa)assert(after[i]>=before[i]);added+=(int)after[i]-before[i];}
        assert(added>0);printf("OEM bloom fixture id=%u added=%lld\n",id,(long long)added);
        assert(gp_render_texture_release(texture));free(mask);free(rgba);
    }
    assert(fgetc(f)==EOF);fclose(f);
}
static void ui_box(uint32_t texture,unsigned colour,int cover,int analytic){
    gp_render_vertex v[4]={{310,210,0,1,0,0,{0}},{330,210,0,1,1,0,{0}},
        {330,230,0,1,1,1,{0}},{310,230,0,1,0,1,{0}}};
    if(cover)for(unsigned i=0;i<4;i++){v[i].x+=(i==1||i==2)?20:-20;v[i].y+=i>=2?20:-20;}
    for(unsigned i=0;i<4;i++){v[i].rgba[0]=v[i].rgba[1]=v[i].rgba[2]=colour;v[i].rgba[3]=255;}
    gp_render_material m={GP_BLEND_ALPHA,0,0,0};
    if(analytic){m.hud_width=m.hud_height=20;m.ui_emission_gain=.20f;
        for(unsigned i=0;i<4;i++){v[i].u*=20;v[i].v*=20;}}
    const uint32_t idx[]={0,1,2,0,2,3};const uint8_t fog[3]={0};
    assert(gp_render_draw_material(&m,texture,v,4,idx,6,1,fog));
}
static void ui_scene(uint32_t texture,int on,int menu,unsigned colour,int cover,int analytic,uint8_t *out){
    setenv("GP_BLOOM",on?"1":"0",1);const float black[3]={0};
    assert(gp_render_begin(menu?GP_RENDER_FRONTEND:GP_RENDER_GAME,W,H,black));
    if(!menu)assert(gp_render_bloom_world_end());
    ui_box(texture,colour,0,analytic);
    if(cover)ui_box(0,0,1,0);
    assert(gp_render_end()&&gp_render_read_rgb(out,sizeof after));
}
static void interface_fixtures(void){
    const uint8_t white[4]={255,255,255,255};
    uint32_t tex=gp_render_texture_rgba(1,1,white,4,1);assert(tex);
    assert(gp_render_texture_ui_emission(tex,.28f));
    for(int menu=0;menu<2;menu++){
        ui_scene(tex,0,menu,255,0,0,before);ui_scene(tex,1,menu,255,0,0,after);assert(extra()>0);
        uint8_t repeated[sizeof after];ui_scene(tex,1,menu,255,0,0,repeated);assert(!memcmp(after,repeated,sizeof after));
        ui_scene(tex,0,menu,255,0,0,repeated);assert(!memcmp(before,repeated,sizeof before));
        ui_scene(tex,1,menu,255,0,0,repeated);assert(!memcmp(after,repeated,sizeof after));
        /* Real SDL G events invalidate cached menus and toggle gameplay UI.
         * A complete tap before the next frame must not disappear. */
        key_event(0,0);ui_scene(tex,1,menu,255,0,0,repeated);assert(!memcmp(before,repeated,sizeof before));
        key_event(1,0);ui_scene(tex,1,menu,255,0,0,repeated);assert(!memcmp(before,repeated,sizeof before));
        key_event(0,0);ui_scene(tex,1,menu,255,0,0,repeated);assert(!memcmp(after,repeated,sizeof after));
        ui_scene(tex,0,menu,50,0,0,before);ui_scene(tex,1,menu,50,0,0,after);assert(!memcmp(before,after,sizeof after));
        ui_scene(tex,0,menu,255,1,0,before);ui_scene(tex,1,menu,255,1,0,after);assert(!memcmp(before,after,sizeof after));
        ui_scene(0,0,menu,255,0,0,before);ui_scene(0,1,menu,255,0,0,after);assert(!memcmp(before,after,sizeof after));
    }
    ui_scene(0,0,0,255,0,1,before);ui_scene(0,1,0,255,0,1,after);assert(extra()>0);
    ui_scene(0,0,0,50,0,1,before);ui_scene(0,1,0,50,0,1,after);assert(!memcmp(before,after,sizeof after));
    /* End-of-stream cache mismatch: retain the identical first draw but
     * remove a later covering panel, forcing replay during cache_end. */
    ui_scene(tex,1,1,255,0,0,before);
    ui_scene(tex,1,1,255,1,0,after);
    ui_scene(tex,1,1,255,0,0,after);assert(!memcmp(before,after,sizeof after));
    const uint8_t soft[4]={255,255,255,100};assert(gp_render_texture_update_rgba(tex,1,1,soft,4));
    assert(gp_render_texture_ui_emission(tex,.28f));
    ui_scene(tex,0,0,255,0,0,before);ui_scene(tex,1,0,255,0,0,after);assert(!memcmp(before,after,sizeof after));
    assert(gp_render_texture_update_rgba(tex,1,1,white,4));
    ui_scene(tex,0,0,255,0,0,before);ui_scene(tex,1,0,255,0,0,after);assert(!memcmp(before,after,sizeof after));
    assert(gp_render_texture_release(tex));assert(!gp_render_texture_ui_emission(tex,.28f));
    puts("PASS interface bloom: HUD/menu cores, analytic primitives, dim/halo/background exclusion, occlusion, cache/toggle and texture lifetime");
}
static void run(unsigned samples,int smaa){
    gp_render_options options={samples,0,GP_RENDER_NEAREST,1,0,smaa,GP_RENDER_ASPECT_AUTO,0,35};
    assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Private selective bloom",0,0,W,H,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);assert(window&&gp_render_open(window));
    gp_render_bloom_shortcut(SDL_SCANCODE_G,NULL);input_window=SDL_GetWindowID(window);focus_event(1);
    source_fixtures(smaa);
    interface_fixtures();
    plain_emission=.65f;
    scene(0,0,0,0,1,0,0);scene(0,1,0,0,1,0,0);assert(extra()>50);
    for(int occluder=1;occluder<=2;occluder++){
        scene(0,0,occluder,0,1,0,0);scene(0,1,occluder,0,1,0,0);assert(!memcmp(before,after,sizeof after));
    }
    plain_emission=0;
    scene(0,0,0,0,1,0,0);scene(0,1,0,0,1,0,0);assert(!memcmp(before,after,sizeof after));
    /* The actual runtime-altered tracer must classify and visibly bloom. */
    uint8_t tracer[16*16*4];for(unsigned y=0;y<16;y++)memcpy(tracer+y*sizeof row,row,sizeof row);
    for(size_t i=0;i<sizeof tracer;i++)if((i&3)!=3&&!tracer[i])tracer[i]=4;
    const gp_bloom_asset *emitter=gp_bloom_match(16,16,tracer,sizeof tracer);assert(emitter&&emitter->gain==1);
    uint32_t actual=gp_render_texture_rgba(16,16,tracer,sizeof tracer,1);assert(actual&&gp_render_texture_emission(actual,emitter->gain,NULL,0));
    scene(actual,0,0,0,1,0,0);scene(actual,1,0,0,1,0,0);assert(extra()>50);assert(gp_render_texture_release(actual));
    /* Known emitters keep glowing at low vertex tint. The old final-colour
     * threshold suppressed this dim red lamp completely. */
    const uint8_t dim_source[]={88,0,0,255};
    uint32_t dim=gp_render_texture_rgba(1,1,dim_source,4,1);assert(dim&&gp_render_texture_emission(dim,1,NULL,0));
    for(int on=0;on<=1;on++){
        setenv("GP_BLOOM",on?"1":"0",1);const float black[3]={0};assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
        box(310,210,20,20,.5f,dim,GP_BLEND_OFF,0,255,1,100,100,100);
        assert(gp_render_bloom_world_end()&&gp_render_end()&&gp_render_read_rgb(on?after:before,sizeof after));
    }
    assert(extra()>0);assert(gp_render_texture_release(dim));
    const uint8_t white[]={255,255,255,255};uint32_t light=gp_render_texture_rgba(1,1,white,4,1);assert(light&&gp_render_texture_emission(light,1,NULL,0));
    smoke_texture=gp_render_texture_rgba(1,1,white,4,1);assert(smoke_texture&&gp_render_texture_diffuse_smoke(smoke_texture,1));
    scene(light,0,0,0,1,0,0);scene(light,1,0,0,1,0,0);unsigned halo=extra();assert(halo>50);
    /* Global physical G events preserve intensity and ignore OS repeat,
     * background input and other windows. No flight/menu/controller gate. */
    key_event(0,0);scene(light,1,0,0,1,0,0);assert(!memcmp(before,after,sizeof after));
    key_event(1,0);scene(light,1,0,0,1,0,0);assert(!memcmp(before,after,sizeof after));
    focus_event(0);key_event(0,0);scene(light,1,0,0,1,0,0);assert(!memcmp(before,after,sizeof after));
    focus_event(1);key_event(1,0);scene(light,1,0,0,1,0,0);assert(!memcmp(before,after,sizeof after));
    key_event(0,1);scene(light,1,0,0,1,0,0);assert(!memcmp(before,after,sizeof after));
    key_event(0,0);scene(light,1,0,0,1,0,0);assert(extra()==halo);
    key_event(0,0);key_event(0,0);scene(light,1,0,0,1,0,0);assert(extra()==halo);
    key_event(0,0);focus_event(0);focus_event(1);scene(light,1,0,0,1,0,0);assert(extra()==halo); /* drop stale pending press */
    gp_render_bloom_set_enabled(0);scene(light,1,0,0,1,0,0);assert(!memcmp(before,after,sizeof after));
    key_event(0,0);scene(light,1,0,0,1,0,0);assert(extra()==halo);
    assert(after[(220*W+308)*3+2]==before[(220*W+308)*3+2]); /* no invented blue */
    for(int occluder=1;occluder<=2;occluder++){scene(light,0,occluder,0,1,0,0);scene(light,1,occluder,0,1,0,0);assert(!memcmp(before,after,sizeof after));}
    scene(light,0,0,1,1,0,0);scene(light,1,0,1,1,0,0);unsigned smoke_halo=extra();assert(smoke_halo<halo*.7&&smoke_halo>halo*.25);
    scene(light,0,0,0,.2f,0,0);scene(light,1,0,0,.2f,0,0);assert(extra()<halo*.35);
    scene(light,0,0,0,1,1,0);scene(light,1,0,0,1,1,0);assert(!memcmp(before,after,sizeof after));
    scene(light,0,0,0,1,0,1);scene(light,1,0,0,1,0,1);assert(!memcmp(before,after,sizeof after));
    /* Classification cannot survive replacement pixels or a released handle. */
    assert(gp_render_texture_update_rgba(light,1,1,white,4));scene(light,0,0,0,1,0,0);scene(light,1,0,0,1,0,0);assert(!memcmp(before,after,sizeof after));
    assert(gp_render_texture_release(light));assert(!gp_render_texture_emission(light,1,NULL,0));
    uint8_t two[]={255,255,255,255,255,255,255,255},mask[]={255,0};light=gp_render_texture_rgba(2,1,two,8,1);assert(gp_render_texture_emission(light,1,mask,2));
    scene(light,0,0,0,1,0,0);scene(light,1,0,0,1,0,0);
    assert(after[(220*W+308)*3]>before[(220*W+308)*3]);assert(after[(220*W+332)*3]==before[(220*W+332)*3]);
    assert(gp_render_texture_release(light));
    /* Keyed additive: a transparent bright texel must not emit, including ONE/ONE alpha=0. */
    uint8_t keyed[]={255,255,255,0};light=gp_render_texture_rgba(1,1,keyed,4,1);assert(gp_render_texture_emission(light,1,NULL,0));
    const float black[3]={0};assert(gp_render_begin(GP_RENDER_GAME,W,H,black));
    box(310,210,20,20,.5f,light,GP_BLEND_ONE_ONE,1,0,1,255,255,255);assert(gp_render_bloom_world_end()&&gp_render_end()&&gp_render_read_rgb(after,sizeof after));
    for(size_t i=0;i<sizeof after;i++)assert(after[i]==0);
    keyed[3]=255;assert(gp_render_texture_update_rgba(light,1,1,keyed,4)&&gp_render_texture_emission(light,1,NULL,0));
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));box(310,210,20,20,.5f,light,GP_BLEND_ONE_ONE,1,0,1,255,255,255);assert(gp_render_bloom_world_end()&&gp_render_end()&&gp_render_read_rgb(after,sizeof after));assert(after[(220*W+308)*3]>0);
    /* Frontend must ignore even classified sources. */
    assert(gp_render_begin(GP_RENDER_FRONTEND,W,H,black));assert(!gp_render_bloom_active());box(310,210,20,20,.5f,light,GP_BLEND_OFF,0,255,1,255,255,255);assert(gp_render_bloom_world_end()&&gp_render_end());
    /* Reallocate attachments across a frontend and odd-size gameplay transition. */
    SDL_SetWindowSize(window,802,602);SDL_PumpEvents();
    assert(gp_render_begin(GP_RENDER_GAME,W,H,black));box(310,210,20,20,.5f,light,GP_BLEND_OFF,0,255,1,255,255,255);assert(gp_render_bloom_world_end()&&gp_render_end());
    SDL_SetWindowSize(window,W,H);SDL_PumpEvents();
    scene(light,0,0,0,1,0,0);scene(light,1,0,0,1,0,0);assert(extra()>50);
    assert(gp_render_texture_release(smoke_texture));
    assert(gp_render_texture_release(light));gp_render_close();SDL_DestroyWindow(window);
    printf("PASS samples=%u smaa=%d: halo=%u smoke=%u, hidden/unknown/HUD excluded; haze, masks, keyed ONE/ONE, mutation and frontend\n",samples,smaa,halo,smoke_halo);
}
int main(void){assert(SDL_Init(SDL_INIT_VIDEO)==0);run(0,0);run(2,0);run(4,0);run(0,1);SDL_Quit();return 0;}
