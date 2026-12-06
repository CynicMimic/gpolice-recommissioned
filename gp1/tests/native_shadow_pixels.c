#include "native_render.h"
#include "engine_live_material.h"
#include "shadows/native_shadow_mesh.h"
#include "shadows/native_shadow_project.h"

#include <SDL2/SDL.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH=320, HEIGHT=240 };

static int ground(void *context,const int32_t origin[3],uint32_t distance,
                  GPShadowReceiverHit *out){
    (void)context;
    assert(origin[1]>0&&distance==200000u);
    out->y=0;
    out->normal[0]=out->normal[2]=0;
    out->normal[1]=16384;
    return 1;
}

static void draw_ground(void){
    const gp_render_material opaque={GP_BLEND_OFF,1,1,0,0,0};
    const gp_render_vertex v[4]={
        {0,0,.9995f,1,0,0,{120,120,120,255}},
        {WIDTH,0,.9995f,1,0,0,{120,120,120,255}},
        {WIDTH,HEIGHT,.9995f,1,0,0,{120,120,120,255}},
        {0,HEIGHT,.9995f,1,0,0,{120,120,120,255}}};
    const uint32_t index[6]={0,1,2,0,2,3};
    const uint8_t fog[3]={0,0,0};
    assert(gp_render_draw_material(&opaque,0,v,4,index,6,1.f,fog));
}

int main(int argc,char **argv){
    unsigned samples=argc>1?(unsigned)strtoul(argv[1],NULL,10):0;
    gp_native_shadow_mesh *mesh=gp_native_shadow_mesh_create();
    gp_native_shadow_geometry *geometry=gp_native_shadow_geometry_create();
    assert(mesh&&geometry);
    const int32_t origin[3]={0,2000,0};
    const int16_t basis[9]={16384,0,0,0,16384,0,0,0,16384};
    assert(gp_native_shadow_mesh_prepare(mesh,GP_NATIVE_SHADOW_HAVOC,
                                         origin,basis,ground,NULL,250));
    const gp_native_shadow_camera camera={
        .position={0,1000,-20000},
        .matrix={16384,0,0,0,16384,0,0,0,16384},
        .focal_x=400,.focal_y=300,
        .view={.width=WIDTH,.height=HEIGHT,.origin_x=WIDTH/2,
               .origin_y=HEIGHT/2,.near_depth=1,.far_depth=32767}};
    assert(gp_native_shadow_project_mesh(geometry,mesh,&camera));
    assert(gp_native_shadow_index_count(geometry)>0);
    const gp_render_vertex *v=gp_native_shadow_vertices(geometry);
    unsigned in_view=0,depth_separated=0;
    for(size_t i=0;i<gp_native_shadow_vertex_count(geometry);i++){
        if(v[i].x<0||v[i].x>=WIDTH||v[i].y<0||v[i].y>=HEIGHT)continue;
        in_view++;
        double source_depth=1.0/(double)v[i].reciprocal_w;
        double old_depth=32767.0/32766.0*(1.0-1.0/(source_depth*16.0));
        if(v[i].depth<.9995f&&old_depth>.9995)depth_separated++;
    }
    assert(in_view>0&&depth_separated>0);

    assert(SDL_Init(SDL_INIT_VIDEO)==0);
    const gp_render_options options={samples,0,GP_RENDER_NEAREST,1,0};
    assert(gp_render_configure(&options)&&gp_render_prepare_window());
    SDL_Window *window=SDL_CreateWindow("Native C060 pixel fixture",0,0,
        WIDTH,HEIGHT,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    assert(window&&gp_render_open(window));
    const float black[3]={0,0,0};
    assert(gp_render_begin(GP_RENDER_GAME,WIDTH,HEIGHT,black));
    draw_ground();
    float scene_depth=-1;
    uint8_t scene_color[4];
    assert(gp_render_debug_color_at(WIDTH/2,HEIGHT/2,scene_color));
    assert(scene_color[0]==120&&scene_color[1]==120&&scene_color[2]==120);
    assert(gp_render_debug_depth_at(WIDTH/2,HEIGHT/2,&scene_depth));
    assert(fabsf(scene_depth-.9995f)<.00005f);
    assert(gp_render_end());
    uint8_t baseline[WIDTH*HEIGHT*3],legacy_depth[WIDTH*HEIGHT*3],enhanced[WIDTH*HEIGHT*3];
    assert(gp_render_read_rgb(baseline,sizeof baseline));
    size_t count=gp_native_shadow_vertex_count(geometry);
    gp_render_vertex *old_vertices=malloc(count*sizeof *old_vertices);
    assert(old_vertices);
    memcpy(old_vertices,v,count*sizeof *old_vertices);
    for(size_t i=0;i<count;i++){
        double z=1.0/(double)v[i].reciprocal_w;
        double depth=32767.0/32766.0*(1.0-1.0/(z*16.0));
        old_vertices[i].depth=(float)fmax(0.0,fmin(1.0,depth));
        old_vertices[i].reciprocal_w=v[i].reciprocal_w/16.f;
    }
    assert(gp_render_begin(GP_RENDER_GAME,WIDTH,HEIGHT,black));
    draw_ground();
    const gp_render_material shadow={GP_BLEND_ALPHA,1,0,0,0,0};
    const uint8_t fog[3]={0,0,0};
    assert(gp_render_draw_material(&shadow,0,old_vertices,count,
        gp_native_shadow_indices(geometry),gp_native_shadow_index_count(geometry),1.f,fog));
    assert(gp_render_end()&&gp_render_read_rgb(legacy_depth,sizeof legacy_depth));
    free(old_vertices);
    assert(gp_render_begin(GP_RENDER_GAME,WIDTH,HEIGHT,black));
    draw_ground();
    uint8_t *crop_before=NULL,*crop_after=NULL;
    size_t crop_count=0,crop_after_count=0;
    assert(gp_render_debug_color_region(0,0,WIDTH,HEIGHT,&crop_before,&crop_count));
    assert(gp_native_shadow_submit(geometry));
    assert(gp_render_debug_color_region(0,0,WIDTH,HEIGHT,&crop_after,&crop_after_count));
    assert(crop_count==crop_after_count);
    unsigned crop_darker=0;
    for(size_t i=0;i<crop_count;i++)if(crop_before[i*4]>crop_after[i*4]+3)crop_darker++;
    assert(crop_darker>30);
    free(crop_before);free(crop_after);
    uint8_t shadow_color[4];
    assert(gp_render_debug_color_at(WIDTH/2,HEIGHT/2,shadow_color));
    assert(shadow_color[0]<=scene_color[0]);
    assert(gp_render_debug_depth_at(WIDTH/2,HEIGHT/2,&scene_depth));
    assert(fabsf(scene_depth-.9995f)<.00005f);
    assert(gp_render_end()&&gp_render_read_rgb(enhanced,sizeof enhanced));
    unsigned darker=0,brighter=0,old_darker=0,deep=0,feather=0;
    for(size_t i=0;i<sizeof baseline;i+=3){
        int delta=(int)baseline[i]-(int)enhanced[i];
        if(delta>3)darker++;
        if(delta<0)brighter++;
        if(enhanced[i]<=5)deep++;
        if(enhanced[i]>10&&enhanced[i]<110)feather++;
        if((int)baseline[i]-(int)legacy_depth[i]>3)old_darker++;
    }
    assert(darker>30&&brighter==0&&old_darker<darker/20);
    assert(deep>0&&(samples||feather==0));
    printf("Near-black core=%u pixels, intermediate edge=%u pixels\n",deep,feather);
    printf("Native C060 depth/alpha pixel fixture darkened %u ground pixels; old 16x depth darkened %u; samples=%u\n",darker,old_darker,samples);
    /* Draw a near ship before a far building and the receiver shadow.
     * Native world policy must defeat painter order and preserve the ship. */
    gp_engine_material_owner owner={.initialized=1};
    owner.state=(gp_engine_material_state){.known=(1u<<20)-1,.shade_mode=2,
        .alpha_state_id=27,.src_blend=5,.dst_blend=6,.z_test=0,.z_write=1};
    gp_native_material_bind(&owner,NULL);gp_native_material_depth_layer(1);
    assert(gp_render_begin(GP_RENDER_GAME,WIDTH,HEIGHT,black));
    gp_render_vertex cover[4]={{0,0,.998f,1,0,0,{30,80,190,255}},
        {WIDTH,0,.998f,1,0,0,{30,80,190,255}},
        {WIDTH,HEIGHT,.998f,1,0,0,{30,80,190,255}},
        {0,HEIGHT,.998f,1,0,0,{30,80,190,255}}};
    const uint32_t cover_idx[6]={0,1,2,0,2,3};
    assert(gp_native_material_draw_projected(0,0,cover,4,cover_idx,6,1,fog));
    for(unsigned i=0;i<4;i++){cover[i].depth=.9995f;cover[i].rgba[0]=220;}
    assert(gp_native_material_draw_projected(0,0,cover,4,cover_idx,6,1,fog));
    assert(gp_native_shadow_submit(geometry));
    assert(gp_render_end()&&gp_render_read_rgb(enhanced,sizeof enhanced));
    for(size_t i=0;i<sizeof enhanced;i+=3)
        assert(enhanced[i]==30&&enhanced[i+1]==80&&enhanced[i+2]==190);
    /* A grazing receiver behind a nearer surface must never be pulled in
     * front by slope-scaled polygon offset. The previous factor=-1 fails. */
    assert(gp_render_begin(GP_RENDER_GAME,WIDTH,HEIGHT,black));
    const gp_render_material solid={.blend=GP_BLEND_OFF,.depth_test=1,.depth_write=1};
    const gp_render_material decal={.blend=GP_BLEND_ALPHA,.depth_test=1,.surface_decal=1};
    for(unsigned i=0;i<4;i++){
        cover[i].depth=(i==1||i==2)?.9f:.1f;
        cover[i].rgba[0]=30;cover[i].rgba[1]=80;cover[i].rgba[2]=190;
    }
    assert(gp_render_draw_material(&solid,0,cover,4,cover_idx,6,1,fog));
    for(unsigned i=0;i<4;i++){
        cover[i].depth+=.001f;
        cover[i].rgba[0]=cover[i].rgba[1]=cover[i].rgba[2]=0;cover[i].rgba[3]=250;
    }
    assert(gp_render_draw_material(&decal,0,cover,4,cover_idx,6,1,fog));
    assert(gp_render_end()&&gp_render_read_rgb(enhanced,sizeof enhanced));
    for(size_t i=0;i<sizeof enhanced;i+=3)
        assert(enhanced[i]==30&&enhanced[i+1]==80&&enhanced[i+2]==190);
    puts("Grazing shadow cannot bleed through a closer surface");
    gp_native_material_depth_layer(0);gp_native_material_bind(NULL,NULL);
    puts("Near ship remains in front of later building and shadow at every pixel");
    gp_render_close();
    SDL_DestroyWindow(window);
    SDL_Quit();
    gp_native_shadow_geometry_destroy(geometry);
    gp_native_shadow_mesh_destroy(mesh);
    return 0;
}
