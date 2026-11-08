#include "engine_line_variants.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *memory;
static int active,reads,draws,lines;
static uint32_t forbidden=UINT32_MAX;
static gp_engine_view view;
static gp_engine_line_variant submitted;
static int reader(void *context,uint32_t address,void *out,size_t size) {
    (void)context;++reads;
    if(address==forbidden || address>0x600000 || size>0x600000-address)return 0;
    memcpy(out,memory+address,size);return 1;
}
static void word(uint32_t address,uint32_t value) {
    assert(address<=0x600000-4);
    for(unsigned i=0;i<4;i++)memory[address+i]=(uint8_t)(value>>(i*8));
}
int gp_native_engine_view(gp_engine_view *out) {if(!active)return 0;*out=view;return 1;}
const char *gp_render_error(void) {return "Unexpected fixture renderer error";}
int gp_render_draw(gp_render_class kind,uint32_t texture,const gp_render_vertex *v,size_t count,const uint32_t *indices,size_t n) {
    assert(kind==GP_RENDER_UI && !texture && count<=4 && n<=6);
    submitted=(gp_engine_line_variant){0};memcpy(submitted.vertices,v,count*sizeof *v);
    memcpy(submitted.indices,indices,n*sizeof *indices);submitted.vertex_count=count;submitted.index_count=n;
    ++draws;return 1;
}
int gp_render_lines(gp_render_class kind,const gp_render_vertex *v,size_t count) {
    assert(kind==GP_RENDER_UI && count==2);submitted=(gp_engine_line_variant){0};
    memcpy(submitted.vertices,v,count*sizeof *v);submitted.vertex_count=count;++lines;return 1;
}
static void unchanged(const gp_engine_line_variant_input *input) {
    gp_engine_line_variant before,out;memset(&before,0x5a,sizeof before);out=before;
    char error[256];assert(!gp_engine_decode_line_variant(&view,input,&out,error,sizeof error));
    assert(error[0] && !memcmp(&before,&out,sizeof out));
}
int main(void) {
    memory=calloc(1,0x600000);assert(memory);
    view=(gp_engine_view){reader,NULL,0x5419cc,640,480,320,240,0,1,1000};
    word(0x53e0b8,0x1000);word(0x100c,0x1100);word(0x1108,5);word(0x110c,7);
    word(0x588afc,640);word(0x579604,1);
    word(0x5429d0,320);word(0x5429d4,240);
    memory[view.palette+9]=63;memory[view.palette+10]=20;memory[view.palette+11]=5;
    gp_engine_line_variant_input input={.entry=0x495020,.x0=(uint32_t)-10,.y0=(uint32_t)-20,
        .x1=10,.y1=20,.arguments={259,0x12345678},.argument_count=2};
    gp_engine_line_variant out;char error[256];
    assert(gp_engine_decode_line_variant(&view,&input,&out,error,sizeof error));
    assert(out.vertex_count==2 && !out.triangles && !out.alpha_blend);
    assert(out.vertices[0].x==315 && out.vertices[0].y==253);
    assert(out.vertices[1].x==335 && out.vertices[1].y==213);
    assert(out.vertices[0].rgba[0]==252 && out.vertices[0].rgba[1]==80 && out.vertices[0].rgba[2]==20);
    assert(out.vertices[0].depth==1 && out.vertices[0].reciprocal_w==1);
    /* Indexed native-line entry deliberately does not clamp or consult width. */
    forbidden=0x588afc;assert(gp_engine_decode_line_variant(&view,&input,&out,error,sizeof error));forbidden=UINT32_MAX;
    input.entry=0x4958a0;input.x1=input.y1=900;
    assert(gp_engine_decode_line_variant(&view,&input,&out,error,sizeof error));
    assert(out.vertex_count==4 && out.triangles && out.index_count==6);
    assert(out.vertices[0].x==320 && out.vertices[0].y==240);
    assert(out.vertices[1].x==959 && out.vertices[1].y==-399);
    assert(out.vertices[2].x==958 && out.vertices[2].y==-398);
    assert(out.vertices[3].x==319 && out.vertices[3].y==239);
    const uint32_t expected[]={0,1,2,0,2,3};assert(!memcmp(out.indices,expected,sizeof expected));
    input=(gp_engine_line_variant_input){.entry=0x495568,.x0=65535,.y0=65529,.x1=900,.y1=900,
        .arguments={1,2,3,4,5,6,128},.argument_count=7};
    assert(gp_engine_decode_line_variant(&view,&input,&out,error,sizeof error));
    assert(out.vertices[0].x==4 && out.vertices[0].y==0 && out.vertices[1].x==639 && out.vertices[1].y==639);
    assert(out.vertices[0].rgba[0]==1 && out.vertices[1].rgba[0]==4 && out.alpha_blend);
    input.entry=0x4960bc;assert(gp_engine_decode_line_variant(&view,&input,&out,error,sizeof error));
    assert(out.vertices[2].rgba[0]==4 && out.vertices[3].rgba[0]==1 && out.vertices[3].x==5 && out.vertices[3].y==1);
    /* Failed preparation preserves the caller's entire output object. */
    forbidden=0x53e0b8;unchanged(&input);forbidden=UINT32_MAX;
    word(0x53e0b8,UINT32_MAX-8);unchanged(&input);word(0x53e0b8,0x1000);
    word(0x100c,UINT32_MAX-8);unchanged(&input);word(0x100c,0x1100);
    word(0x588afc,0);unchanged(&input);word(0x588afc,640);
    input.arguments[3]=256;unchanged(&input);input.arguments[3]=4;
    input.argument_count=6;unchanged(&input);input.argument_count=7;
    input.entry=0x495274;unchanged(&input);input.entry=0x495020;input.argument_count=2;input.arguments[0]=3;
    memory[view.palette+9]=64;unchanged(&input);memory[view.palette+9]=63;
    forbidden=view.palette+9;unchanged(&input);forbidden=UINT32_MAX;
    /* Inactive adapter does not read memory or consume original arguments. */
    reads=0;assert(!gp_native_line_variant_entry(0,0,0,0,0,UINT32_MAX));assert(!reads && !lines && !draws);
    active=1;for(unsigned i=0;i<7;i++)word(0x2004+i*4,(unsigned[]){1,2,3,4,5,6,128}[i]);
    assert(gp_native_line_variant_entry(0x495568,1,2,3,4,0x2000));assert(lines==1 && submitted.vertices[0].rgba[3]==128);
    word(0x579604,0);assert(gp_native_line_variant_entry(0x4960bc,1,2,3,4,0x2000));
    assert(draws==1 && submitted.vertices[0].rgba[3]==255 && submitted.vertices[2].rgba[0]==4);
    word(0x2004,3);word(0x2008,0x12345678);
    assert(gp_native_line_variant_entry(0x495020,1,2,3,4,0x2000));assert(lines==2 && submitted.vertices[0].rgba[0]==252);
    assert(gp_native_line_variant_entry(0x4958a0,1,2,3,4,0x2000));assert(draws==2 && submitted.vertex_count==4);
    free(memory);puts("Native indexed/gradient line boundaries and direct adapters passed");return 0;
}
