#include "engine_geometry.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void corner(const gp_engine_face *face,float x,float y,float u,float v,unsigned alpha) {
    for(size_t i=0;i<face->vertex_count;i++)if(face->vertices[i].x==x && face->vertices[i].y==y) {
        const gp_render_vertex *p=&face->vertices[i];
        assert(fabsf(p->u-u)<1e-7f && fabsf(p->v-v)<1e-7f);
        assert(p->rgba[0]==255 && p->rgba[1]==255 && p->rgba[2]==255 && p->rgba[3]==alpha);
        assert(p->depth==1 && p->reciprocal_w==1);return;
    }
    assert(!"Missing expected corner");
}
int main(void) {
    gp_engine_rect viewport={0,0,640,480};
    gp_engine_sprite sprite={.source_width=15,.source_height=31,.x=10,.y=85};
    gp_engine_face face;char error[160];
    assert(gp_engine_decode_flagged_texture_sprite(&sprite,&viewport,32,16,7,1,1,&face,error,sizeof error));
    assert(!error[0] && face.vertex_count==4 && face.index_count==6);
    corner(&face,10,85,0,0,128);corner(&face,25,116,31.0f/32,15.0f/16,128);
    assert(gp_engine_decode_flagged_texture_sprite(&sprite,&viewport,32,16,2,1,0,&face,error,sizeof error));
    corner(&face,10,85,0,0,255);
    sprite.x=-4;sprite.y=-8;
    assert(gp_engine_decode_flagged_texture_sprite(&sprite,&viewport,32,16,7,0,1,&face,error,sizeof error));
    corner(&face,0,0,8.0f/32,4.0f/16,255);corner(&face,11,23,31.0f/32,15.0f/16,255);
    sprite.x=632;sprite.y=470;
    assert(gp_engine_decode_flagged_texture_sprite(&sprite,&viewport,32,16,7,0,1,&face,error,sizeof error));
    corner(&face,632,470,0,0,255);corner(&face,640,480,10.0f/32,8.0f/16,255);
    viewport.x=8;viewport.y=12;sprite.x=10;sprite.y=85;
    assert(gp_engine_decode_flagged_texture_sprite(&sprite,&viewport,32,16,7,0,1,&face,error,sizeof error));
    corner(&face,18,97,0,0,255);
    /* A missing storage flag must not turn into permissive source clamping. */
    memset(&face,0xa5,sizeof face);gp_engine_face before=face;
    assert(!gp_engine_decode_flagged_texture_sprite(&sprite,&viewport,32,16,5,0,1,&face,error,sizeof error));
    assert(error[0] && !memcmp(&face,&before,sizeof face));
    /* The actual boot call is empty before texture/source validation. */
    sprite.x=855;
    assert(gp_engine_decode_flagged_texture_sprite(&sprite,&viewport,0,0,7,1,1,&face,error,sizeof error));
    assert(!error[0] && !face.vertex_count && !face.index_count);
    sprite.x=INT_MIN;sprite.y=INT_MIN;
    assert(gp_engine_decode_flagged_texture_sprite(&sprite,&viewport,32,16,7,0,1,&face,error,sizeof error));
    assert(!face.vertex_count);
    sprite.x=0;sprite.y=0;sprite.source_width=17;
    memset(&face,0xa5,sizeof face);before=face;
    assert(!gp_engine_decode_flagged_texture_sprite(&sprite,&viewport,32,16,7,0,1,&face,error,sizeof error));
    assert(!memcmp(&face,&before,sizeof face));
    puts("Native sprite storage: actual 15x31 logical crop, physical 32x16 UVs, clipping, alpha, source rejection and empty bounds pass");
    return 0;
}
