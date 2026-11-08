#include "engine_quad_family.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

int main(void){
    gp_engine_direct_quad source={2,3,10,7,5,9,128};
    gp_engine_rect viewport={20,30,640,480};
    gp_engine_quad_result got={0},before;char error[160];
    assert(gp_engine_decode_direct_quad(&source,&viewport,32,16,0,1,0,&got,error,sizeof error));
    assert(got.face.vertex_count==4&&got.face.index_count==6);
    assert(got.face.vertices[0].x==25&&got.face.vertices[0].y==39);
    assert(got.face.vertices[2].x==35&&got.face.vertices[2].y==46);
    assert(got.face.vertices[0].u==2.f/32&&got.face.vertices[2].v==10.f/16);
    assert(got.face.vertices[3].rgba[3]==128&&got.blend_enabled&&!got.color_key);
    for(unsigned flags=0;flags<256;++flags)for(unsigned opacity=0;opacity<2;++opacity)
    for(unsigned keyed=0;keyed<2;++keyed){
        assert(gp_engine_decode_direct_quad(&source,&viewport,32,16,flags,opacity,keyed,&got,error,sizeof error));
        assert(got.blend_enabled==!!((opacity&&source.alpha!=255)||((flags&1u)&&keyed)));
        assert(got.color_key==!!((flags&1u)&&!keyed));
        for(unsigned i=0;i<4;++i)assert(got.face.vertices[i].rgba[0]==255&&got.face.vertices[i].rgba[3]==128);
    }
    assert(gp_engine_decode_direct_quad(&source,&viewport,32,16,1,0,1,&got,error,sizeof error));
    assert(got.blend_enabled&&!got.color_key);
    assert(gp_engine_decode_direct_quad(&source,&viewport,32,16,1,0,0,&got,error,sizeof error));
    assert(!got.blend_enabled&&got.color_key);
    source.x=-1000;
    assert(gp_engine_decode_direct_quad(&source,&viewport,32,16,0,1,0,&got,error,sizeof error));
    assert(got.face.vertex_count==4&&got.face.vertices[0].x==-980);
    before=got;source.source_x=31;
    assert(!gp_engine_decode_direct_quad(&source,&viewport,32,16,0,1,0,&got,error,sizeof error));
    assert(!memcmp(&before,&got,sizeof got));
    gp_engine_scaled_quad scaled={.source_x=2,.source_y=3,.source_width=10,.source_height=7,
        .x=-2,.y=4,.width=20,.height=14,.orientation=1,.top_rgb=0x128ad4,.bottom_rgb=0xe43791};
    gp_engine_rect scaled_view={5,7,32,24};
    assert(gp_engine_decode_scaled_quad(0x49d0b4,&scaled,&scaled_view,32,16,0,1,0,&got,error,sizeof error));
    assert(got.face.vertex_count==4&&got.face.vertices[0].x==5&&got.face.vertices[0].y==11);
    assert(got.face.vertices[0].u==3.f/32&&got.face.vertices[2].u==12.f/32);
    assert(got.face.vertices[0].rgba[0]==255&&got.face.vertices[0].rgba[3]==128&&got.blend_enabled);
    assert(gp_engine_decode_scaled_quad(0x49da44,&scaled,&scaled_view,32,16,0,1,0,&got,error,sizeof error));
    assert(got.face.vertices[0].rgba[3]==255&&got.face.vertices[0].rgba[0]==0xde&&got.face.vertices[0].rgba[2]==0xd4);
    assert(got.face.vertices[2].rgba[0]==0xf7&&got.face.vertices[2].rgba[2]==0x91);
    scaled.y=20;
    assert(gp_engine_decode_scaled_quad(0x49da44,&scaled,&scaled_view,32,16,0,1,0,&got,error,sizeof error));
    assert(got.face.vertices[2].y==31&&got.face.vertices[2].v==5.f/16);
    scaled.source_x=-4;scaled.source_y=-7;
    scaled.source_width=127;scaled.source_height=131;
    assert(gp_engine_decode_scaled_quad(0x49da44,&scaled,&scaled_view,32,16,0,1,0,&got,error,sizeof error));
    before=got;scaled.source_width=INT_MAX;
    assert(!gp_engine_decode_scaled_quad(0x49da44,&scaled,&scaled_view,32,16,0,1,0,&got,error,sizeof error));
    assert(!memcmp(&before,&got,sizeof got));
    scaled.source_width=127;scaled.source_y=INT_MIN;
    assert(!gp_engine_decode_scaled_quad(0x49da44,&scaled,&scaled_view,32,16,0,1,0,&got,error,sizeof error));
    assert(!memcmp(&before,&got,sizeof got));
    puts("Native quad family: direct and scaled geometry, colour, alpha and OEM bottom crop pass");
    return 0;
}
