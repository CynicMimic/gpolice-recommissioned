#include "engine_scaled_material.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    gp_engine_scaled_material_input in={.entry=0x49d0b4,.emits_quad=1,
        .cache_word=2,.bound_texture=1,.texture_binding=2,.resource_flags6=1,
        .opacity_enabled=1,.orientation=1,.alpha_capability=0,.alpha_state_id=27};
    gp_engine_scaled_material_result out={0},prior;char error[128];
    assert(gp_engine_scaled_material_events(&in,&out,error,sizeof error));
    assert(out.event_count==4&&out.events[0].id==1&&out.events[0].value==2);
    assert(out.events[1].id==9&&out.events[1].value==1);
    assert(out.events[2].id==27&&out.events[2].value==1);
    assert(out.events[3].id==41&&out.events[3].value==1);
    assert(out.cache_word==12&&out.bound_texture==2&&out.vertex_alpha==128);
    in.entry=0x49da44;in.cache_word=0;in.resource_flags6=0;
    assert(gp_engine_scaled_material_events(&in,&out,error,sizeof error));
    assert(out.event_count==3&&out.events[1].id==9&&out.events[1].value==2);
    assert(out.vertex_alpha==255&&out.cache_word==10);
    prior=out;in.emits_quad=0;
    assert(gp_engine_scaled_material_events(&in,&out,error,sizeof error));
    assert(out.event_count==0&&out.cache_word==0&&out.bound_texture==1);
    prior=out;in.alpha_state_id=14;
    assert(!gp_engine_scaled_material_events(&in,&out,error,sizeof error));
    assert(!memcmp(&out,&prior,sizeof out));
    puts("Scaled material: ordered bind/shade/alpha/key transitions and no-draw pass");
}
