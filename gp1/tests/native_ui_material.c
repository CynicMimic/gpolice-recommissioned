#include "engine_ui_material.h"
#include <assert.h>
#include <stdio.h>

int main(void){
    char error[128];gp_engine_ui_material_result out;
    gp_engine_ui_material_input in={.entry=0x49c2d4,.emits_quad=1,
        .cache_word=0x10002,.bound_texture=1,.texture_binding=2,
        .resource_flags6=1,.alpha=128,.opacity_enabled=1,
        .alpha_capability=0,.alpha_state_id=27};
    assert(gp_engine_ui_material_events(&in,&out,error,sizeof error));
    assert(out.event_count==4&&out.events[0].id==1&&out.events[0].value==2);
    assert(out.events[1].id==9&&out.events[1].value==1);
    assert(out.events[2].id==27&&out.events[2].value==1);
    assert(out.events[3].id==41&&out.events[3].value==1);
    assert(out.cache_word==0x1000c&&out.bound_texture==2);
    in.entry=0x49c778;in.cache_word=0;in.bound_texture=2;
    in.sprite_flags=1;in.opacity_enabled=1;in.alpha_capability=1;
    assert(gp_engine_ui_material_events(&in,&out,error,sizeof error));
    assert(out.vertex_alpha==128&&out.event_count==1&&out.events[0].id==27&&out.events[0].value==1);
    in.emits_quad=0;
    assert(gp_engine_ui_material_events(&in,&out,error,sizeof error));
    assert(!out.event_count&&out.cache_word==0&&out.bound_texture==2);
    in.emits_quad=1;in.resource_flags6=0;in.alpha_capability=0;
    for(unsigned family=0;family<2;++family){
        in.entry=family?0x49e480:0x49c2d4;
        in.alpha=0x100;in.opacity_enabled=1;
        assert(gp_engine_ui_material_events(&in,&out,error,sizeof error));
        assert(out.vertex_alpha==0&&out.event_count==1&&out.events[0].id==27&&out.events[0].value==1);
        in.alpha=0x1ff;
        assert(gp_engine_ui_material_events(&in,&out,error,sizeof error));
        assert(out.vertex_alpha==255&&out.event_count==1&&out.events[0].id==27&&out.events[0].value==1);
        in.alpha=0x100;in.opacity_enabled=0;
        assert(gp_engine_ui_material_events(&in,&out,error,sizeof error));
        assert(out.vertex_alpha==0&&out.event_count==0);
    }
    in.alpha=255;in.alpha_state_id=99;
    assert(!gp_engine_ui_material_events(&in,&out,error,sizeof error));
    puts("PASS native UI material bounds and event order");return 0;
}
