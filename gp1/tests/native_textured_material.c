#include "engine_textured_material.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static gp_engine_textured_material_input base(uint32_t entry){
    gp_engine_textured_material_input in={0};
    in.entry=entry;in.polygon_count=4;in.texture_binding=17;in.bound_texture=9;
    in.alpha_state_id=27;in.opacity=128;in.opacity_enabled=1;
    in.blend_primary_src=2;in.blend_primary_dst=2;
    in.blend_secondary_src=5;in.blend_secondary_dst=6;
    return in;
}
static gp_engine_textured_material_result decode(const gp_engine_textured_material_input *in){
    gp_engine_textured_material_result out;char error[128];
    assert(gp_engine_textured_material_events(in,&out,error,sizeof error));
    assert(!error[0]);return out;
}
static void event(const gp_engine_textured_material_result *out,size_t i,uint32_t id,uint32_t value){
    assert(i<out->event_count&&out->events[i].id==id&&out->events[i].value==value);
}
int main(void){
    gp_engine_textured_material_input in=base(0x499138);
    in.cache_word=0x55660c1a;in.face_flags6=1;in.alpha_capability=0;
    gp_engine_textured_material_result out=decode(&in);
    assert(out.event_count==4&&out.cache_word==((in.cache_word&~10u)|4u));
    event(&out,0,1,17);event(&out,1,9,1);event(&out,2,27,0);event(&out,3,41,1);
    /* The high inherited cache fields survive all low-byte transitions. */
    assert((out.cache_word&0xffff0000u)==(in.cache_word&0xffff0000u));
    in=base(0x499608);in.cache_word=0x480;in.texture_flags5=0x30;
    out=decode(&in);assert(out.event_count==6);
    event(&out,0,1,17);event(&out,1,27,1);
    event(&out,2,19,2);event(&out,3,20,2);
    event(&out,4,19,5);event(&out,5,20,6);
    assert((out.cache_word&0xc00)==0x400&&out.vertex_alpha==128);
    in=base(0x499608);in.opacity_enabled=0;in.cache_word=8;in.bound_texture=17;
    out=decode(&in);assert(!out.event_count&&(out.cache_word&8)); /* Inherited alpha. */
    in=base(0x49b5e4);in.cache_word=0x10;in.texture_flags5=0x40;
    out=decode(&in);assert(out.event_count==2);event(&out,1,33,0);
    assert(!(out.cache_word&0x10)&&out.vertex_alpha==255);
    in=base(0x49b5f4);in.opacity_enabled=0;in.cache_word=8;
    out=decode(&in);assert(out.event_count==2);event(&out,1,27,0);
    assert(out.vertex_alpha==128&&!(out.cache_word&8));
    in=base(0x49b5f4);in.polygon_count=2;
    out=decode(&in);assert(!out.event_count&&!out.emits_fan&&out.bound_texture==9);
    gp_engine_textured_material_result unchanged;memset(&out,0xa5,sizeof out);unchanged=out;
    char error[128];in.entry=0x496c30;
    assert(!gp_engine_textured_material_events(&in,&out,error,sizeof error));
    assert(error[0]&&!memcmp(&out,&unchanged,sizeof out));
    in=base(0x499608);in.alpha_state_id=14;
    assert(!gp_engine_textured_material_events(&in,&out,error,sizeof error));
    assert(error[0]&&!memcmp(&out,&unchanged,sizeof out));
    puts("Native textured material: ordered states, inherited cache, stipple, alpha and input bounds passed");
    return 0;
}
