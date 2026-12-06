#include "native_polygon_fixture.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>

static unsigned submissions;
static gp_render_class submitted_class;
static gp_render_vertex submitted[GP_ENGINE_FACE_VERTICES];
const char *gp_render_error(void){return "Unexpected fixture render failure";}
int gp_render_draw(gp_render_class kind,uint32_t texture,const gp_render_vertex *vertices,size_t count,const uint32_t *indices,size_t index_count) {
    assert(!texture && count>=3 && index_count==(count-2)*3 && indices);
    submitted_class=kind;memcpy(submitted,vertices,count*sizeof *vertices);++submissions;return 1;
}
static gp_engine_polygon_variant decode(uint32_t entry) {
    gp_engine_polygon_variant out;char error[256];
    assert(gp_engine_decode_polygon_variant(&view,entry,0x600500,&out,error,sizeof error));assert(!error[0]);return out;
}
static void invalid(uint32_t entry) {
    gp_engine_polygon_variant out,before;memset(&out,0xa5,sizeof out);before=out;char error[256];
    assert(!gp_engine_decode_polygon_variant(&view,entry,0x600500,&out,error,sizeof error));
    assert(error[0] && !memcmp(&before,&out,sizeof out));
}
int main(void) {
    fixture();gp_engine_polygon_variant p=decode(0x496530);
    assert(p.face.vertex_count==3 && p.face.index_count==3 && !p.alpha_blend && !p.gouraud);
    assert(p.face.vertices[0].x==10 && p.face.vertices[0].y==10);
    assert(p.face.vertices[0].rgba[0]==252 && p.face.vertices[0].rgba[1]==128 && p.face.vertices[0].rgba[2]==68 && p.face.vertices[0].rgba[3]==0);
    assert(fabsf(p.face.vertices[1].reciprocal_w-.005f)<1e-8f && p.face.vertices[0].depth<p.face.vertices[1].depth);
    word(0x53e008,65);p=decode(0x4968ac);assert(p.alpha_blend && p.face.vertices[0].rgba[0]==63 && p.face.vertices[0].rgba[3]==128);
    half(0x53dd30,1);half(0x53dd32,8);half(0x53dd34,16);
    p=decode(0x497368);assert(p.gouraud && !p.alpha_blend);
    assert(p.face.vertices[0].rgba[0]==15 && p.face.vertices[1].rgba[0]==126 && p.face.vertices[2].rgba[0]==252);
    p=decode(0x49777c);assert(p.alpha_blend && p.face.vertices[2].rgba[3]==128);
    word(0x630008,262144+8192);word(0x630014,524288);word(0x630020,1048576);
    p=decode(0x497bac);assert(p.gouraud && p.face.vertices[0].rgba[0]==64 && p.face.vertices[1].rgba[0]==126);
    p=decode(0x497fd4);assert(p.alpha_blend && p.face.vertices[2].rgba[3]==128);
    point(0,-100,100,100);point(1,300,-300,100);p=decode(0x497bac);
    assert(p.face.vertices[0].x==0 && p.face.vertices[0].y==0 && p.face.vertices[1].x==159 && p.face.vertices[1].y==119);
    gp_engine_polygon_variant gpu;char gpu_error[256];
    assert(gp_engine_decode_polygon_variant_for_gpu(&view,0x497bac,0x600500,&gpu,gpu_error,sizeof gpu_error));
    assert(gpu.face.vertices[0].x==-100 && gpu.face.vertices[0].y==-100);
    assert(gpu.face.vertices[1].x==300 && gpu.face.vertices[1].y==300);
    assert(gpu.face.vertices[0].reciprocal_w==p.face.vertices[0].reciprocal_w);
    view.depth_scale=1.f/16.f;
    assert(gp_engine_decode_polygon_variant_for_gpu(&view,0x497bac,0x600500,&gpu,gpu_error,sizeof gpu_error));
    assert(fabsf(gpu.face.vertices[0].reciprocal_w-.16f)<1e-7f);
    view.depth_scale=0;
    polygon(40,1);for(unsigned i=0;i<40;i++)point(i,10+(int16_t)i,-10,100);
    assert(decode(0x497368).face.vertex_count==32 && decode(0x49777c).face.index_count==90);
    assert(decode(0x496530).face.vertex_count==40);
    half(0x600000,2);assert(!decode(0x496530).face.vertex_count && !decode(0x497368).face.vertex_count);
    polygon(3,1);point(0,10,-10,100);point(1,70,-10,200);point(2,10,-70,400);
    word(0x610030,0x610000);invalid(0x497bac); /* Closed pointer cycle. */
    word(0x610030,0);word(0x610020,0x620400);invalid(0x497bac); /* Broken edge endpoint. */
    polygon(3,1);word(0x61000c,0);invalid(0x497fd4);
    polygon(3,1);word(0x630008,UINT_MAX);invalid(0x497bac);
    polygon(3,1);half(0x53dd30,65535);invalid(0x497368);
    polygon(3,1);word(0x53e008,INT_MAX);invalid(0x496530);
    word(0x53e008,256);point(0,10,-10,0);invalid(0x496530);
    point(0,10,-10,100);word(0x579608,256);invalid(0x4968ac);
    word(0x579608,128);invalid(0x496c30); /* Existing flat family is not this API. */
    word(0x53e020,UINT_MAX-8);invalid(0x496530);word(0x53e020,0x620000);
    assert(!gp_native_polygon_variant_entry(0x496530,0x600500));
    active=1;assert(gp_native_polygon_variant_entry(0x496530,0x600500));assert(submissions==1 && submitted_class==GP_RENDER_OPAQUE && submitted[0].rgba[3]==255);
    word(0x53e010,100);word(0x5429d0,7);word(0x5429d4,(uint32_t)-3);
    assert(gp_native_polygon_variant_entry(0x497fd4,0x600500));assert(submissions==2 && submitted_class==GP_RENDER_BLEND && submitted[0].rgba[3]==128);
    assert(submitted[0].x==17 && submitted[0].y==7 && fabsf(submitted[0].reciprocal_w-.005f)<1e-8f);
    assert(view.depth_bias==0 && view.origin_x==0 && view.origin_y==0); /* Refresh is local to the draw. */
    word(0x579604,0);assert(gp_native_polygon_variant_entry(0x497fd4,0x600500));assert(submissions==3 && submitted_class==GP_RENDER_OPAQUE && submitted[0].rgba[3]==255);
    puts("Native polygon variants: six families, lighting ratios/truncation, source cap, coordinate/depth/alpha, checked malformed boundaries and adapter pass");
    free(memory);return 0;
}
