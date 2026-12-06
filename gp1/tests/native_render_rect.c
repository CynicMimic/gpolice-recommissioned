#include "engine_rect.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int active=1;static unsigned draws,reads;static gp_engine_rectangle submitted;
static uint32_t words[12];
static const uint32_t addresses[]={0x53e0b8,0x100c,0x1108,0x110c,0x1118,0x111c,
    0x57969c,0x579604,0x2004,0x2008,0x200c,0x2010};
static int reader(void *context,uint32_t address,void *out,size_t size) {
    (void)context;assert(size==4);++reads;
    for(unsigned i=0;i<12;i++)if(addresses[i]==address) {
        uint8_t *b=out;for(unsigned j=0;j<4;j++)b[j]=(uint8_t)(words[i]>>(j*8));return 1;
    }
    assert(!"Rectangle adapter attempted to read an unexpected address");return 0;
}
int gp_native_engine_view(gp_engine_view *view) {
    if(!active)return 0;
    *view=(gp_engine_view){.read=reader,.width=640,.height=480};return 1;
}
const char *gp_render_error(void){return "Unexpected rectangle renderer failure";}
int gp_render_draw(gp_render_class kind,uint32_t texture,const gp_render_vertex *v,size_t nv,const uint32_t *indices,size_t ni) {
    assert(kind==GP_RENDER_UI && !texture && nv==4 && ni==6);++draws;
    memcpy(submitted.vertices,v,nv*sizeof *v);memcpy(submitted.indices,indices,ni*sizeof *indices);
    submitted.vertex_count=nv;submitted.index_count=ni;return 1;
}
int main(void) {
    gp_engine_rect viewport={5,-7,100,80};
    gp_engine_rectangle_input input={10,20,30,40,{63,32,1,128}};
    gp_engine_rectangle out;char error[128];
    assert(gp_engine_decode_rectangle(&input,&viewport,0,1,&out,error,sizeof error));
    assert(!*error && out.vertex_count==4 && out.index_count==6 && out.alpha_blend);
    assert(out.vertices[0].x==15 && out.vertices[0].y==13 && out.vertices[2].x==44 && out.vertices[2].y==52);
    for(unsigned i=0;i<4;i++) {
        assert(out.vertices[i].depth==1 && out.vertices[i].reciprocal_w==1 && !out.vertices[i].u && !out.vertices[i].v);
        assert(out.vertices[i].rgba[0]==252 && out.vertices[i].rgba[1]==128 && out.vertices[i].rgba[2]==4 && out.vertices[i].rgba[3]==128);
    }
    assert(!memcmp(out.indices,(uint32_t[]){0,1,2,0,2,3},sizeof out.indices));
    assert(gp_engine_decode_rectangle(&input,&viewport,1,0,&out,error,sizeof error));
    assert(!out.alpha_blend && out.vertices[2].x==45 && out.vertices[2].y==53 && out.vertices[2].rgba[3]==128);
    input=(gp_engine_rectangle_input){(uint32_t)-3,(uint32_t)-2,5,4,{63,0,0,255}};
    assert(gp_engine_decode_rectangle(&input,&viewport,0,1,&out,error,sizeof error));
    assert(out.vertices[0].x==5 && out.vertices[0].y==-7 && out.vertices[2].x==6 && out.vertices[2].y==-6 && !out.alpha_blend);
    input=(gp_engine_rectangle_input){98,79,8,8,{0,0,63,0}};
    assert(gp_engine_decode_rectangle(&input,&viewport,0,1,&out,error,sizeof error));
    assert(out.vertices[0].x==103 && out.vertices[0].y==72 && out.vertices[2].x==105 && out.vertices[2].y==73);
    assert(gp_engine_decode_rectangle(&input,&viewport,1,1,&out,error,sizeof error));
    assert(out.vertices[2].x==106 && out.vertices[2].y==74);
    input.x=101;assert(gp_engine_decode_rectangle(&input,&viewport,1,1,&out,error,sizeof error));assert(!out.vertex_count && !out.index_count);
    input=(gp_engine_rectangle_input){100,80,1,1,{0,63,0,255}};
    assert(gp_engine_decode_rectangle(&input,&viewport,0,1,&out,error,sizeof error));
    assert(out.vertex_count==4 && out.vertices[0].x==out.vertices[2].x && out.vertices[0].y==out.vertices[2].y);
    assert(gp_engine_decode_rectangle(&input,&viewport,1,1,&out,error,sizeof error));
    assert(out.vertices[2].x-out.vertices[0].x==1 && out.vertices[2].y-out.vertices[0].y==1);
    /* The original performs signed tests on wrapped32-bit intermediate sums. */
    input=(gp_engine_rectangle_input){INT32_MAX,0,2,2,{1,2,3,4}};viewport.x=1;
    assert(gp_engine_decode_rectangle(&input,&viewport,0,1,&out,error,sizeof error));
    assert(out.vertices[0].x==(float)INT32_MIN && out.vertices[1].x==(float)(INT32_MIN+1));
    gp_engine_rectangle before=out;
    for(unsigned c=0;c<4;c++) {
        uint32_t valid=input.rgba[c];input.rgba[c]=c==3?256:64;
        assert(!gp_engine_decode_rectangle(&input,&viewport,0,1,&out,error,sizeof error));
        assert(*error && !memcmp(&before,&out,sizeof out));input.rgba[c]=valid;
    }
    viewport.width=0;assert(!gp_engine_decode_rectangle(&input,&viewport,0,1,&out,error,sizeof error));
    viewport.width=16385;assert(!gp_engine_decode_rectangle(&input,&viewport,0,1,&out,error,sizeof error));viewport.width=100;
    viewport.height=-1;assert(!gp_engine_decode_rectangle(&input,&viewport,0,1,&out,error,sizeof error));viewport.height=80;
    assert(!gp_engine_decode_rectangle(NULL,&viewport,0,1,&out,error,sizeof error));
    assert(!gp_engine_decode_rectangle(&input,NULL,0,1,&out,error,sizeof error));
    assert(!gp_engine_decode_rectangle(&input,&viewport,0,1,NULL,error,sizeof error));
    input=(gp_engine_rectangle_input){0,0,0,10,{999,999,999,999}};
    assert(gp_engine_decode_rectangle(&input,&viewport,0,1,&out,error,sizeof error) && !out.vertex_count);
    /* Direct adapter reads only the named scalar scene fields and arguments. */
    uint32_t setup[]={0x1000,0x1100,5,7,640,480,0,1,63,32,1,128};memcpy(words,setup,sizeof words);
    assert(gp_native_rectangle_entry(10,20,30,40,0x2000));assert(draws==1 && reads==12);
    assert(submitted.vertices[0].x==15 && submitted.vertices[0].y==27 && submitted.vertices[2].x==44 && submitted.vertices[2].y==66);
    assert(submitted.vertices[0].rgba[0]==252 && submitted.vertices[0].rgba[3]==128);
    words[6]=UINT32_MAX;words[7]=0;words[11]=0;
    assert(gp_native_rectangle_entry(10,20,30,40,0x2000));assert(draws==2);
    assert(submitted.vertices[2].x==45 && submitted.vertices[2].y==67 && submitted.vertices[0].rgba[3]==255);
    assert(gp_native_rectangle_entry(0,0,0,10,0x2000));assert(draws==2);
    active=0;unsigned old_reads=reads;assert(!gp_native_rectangle_entry(0,0,10,10,0x2000));assert(reads==old_reads && draws==2);
    puts("Native rectangle: endpoint modes, clipping, RGB6, alpha-enable, empty/degenerate/wrapped geometry, invalid input and direct adapter passed");
}
