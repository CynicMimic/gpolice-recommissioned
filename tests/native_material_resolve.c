#include "engine_material_resolve.h"
#include <assert.h>
#include <stdio.h>

int main(void){
    char error[128];
    const uint32_t all=GP_MS_TEXTURE|GP_MS_Z_TEST|GP_MS_Z_WRITE|
        GP_MS_SRC_BLEND|GP_MS_DST_BLEND|GP_MS_ALPHA|GP_MS_STIPPLE|
        GP_MS_COLOR_KEY|GP_MS_SHADE;
    gp_engine_material_state s={.device_texture_token=17,.z_test=1,
        .z_write=0,.src_blend=5,.dst_blend=6,.alpha_enabled=1,
        .shade_mode=1,.known=all,.alpha_state_id=27};
    gp_render_material out={GP_BLEND_ONE_ONE,0,1,1};
    assert(gp_engine_material_resolve(&s,1,0,1,&out,error,sizeof error));
    assert(out.blend==GP_BLEND_ALPHA && out.depth_test==1 &&
        out.depth_write==0 && out.cutout==0);
    s.known|=GP_MS_PERSPECTIVE;s.perspective=0;
    assert(gp_engine_material_resolve(&s,1,0,1,&out,error,sizeof error));
    assert(out.affine_texture==1); /* Exact source state remains available. */
    s.perspective=1;
    assert(gp_engine_material_resolve(&s,1,0,1,&out,error,sizeof error));
    assert(out.affine_texture==0);
    gp_render_material accepted=out;
    s.known&=~GP_MS_Z_WRITE;
    assert(!gp_engine_material_resolve(&s,1,0,1,&out,error,sizeof error));
    assert(out.blend==accepted.blend && out.depth_write==accepted.depth_write);
    s.known=all;s.stipple_enabled=1;
    assert(!gp_engine_material_resolve(&s,1,0,1,&out,error,sizeof error));
    s.stipple_enabled=0;
    assert(gp_engine_material_resolve(&s,1,0,0,&out,error,sizeof error));
    assert(out.flat_shading==1);
    assert(!gp_engine_material_resolve(&s,0,0,1,&out,error,sizeof error));
    s.shade_mode=2;s.src_blend=2;s.dst_blend=2;
    assert(gp_engine_material_resolve(&s,1,0,0,&out,error,sizeof error));
    assert(out.blend==GP_BLEND_ONE_ONE&&out.cutout==0);
    assert(gp_engine_material_resolve(&s,1,1,0,&out,error,sizeof error));
    assert(out.blend==GP_BLEND_ONE_ONE&&out.cutout==1);
    s.src_blend=5;s.dst_blend=2;
    assert(gp_engine_material_resolve(&s,1,1,0,&out,error,sizeof error));
    assert(out.blend==GP_BLEND_ALPHA_ONE&&out.cutout==0);
    s.dst_blend=9;
    assert(!gp_engine_material_resolve(&s,1,0,0,&out,error,sizeof error));
    s.alpha_enabled=0;s.color_key_enabled=1;
    assert(gp_engine_material_resolve(&s,1,1,0,&out,error,sizeof error));
    assert(out.blend==GP_BLEND_OFF && out.cutout==1);
    s.alpha_enabled=1;s.dst_blend=6;
    assert(gp_engine_material_resolve(&s,1,1,0,&out,error,sizeof error));
    assert(out.cutout==1 && out.blend==GP_BLEND_ALPHA);
    s.color_key_enabled=0;s.alpha_state_id=33;s.alpha_enabled=0;
    assert(gp_engine_material_resolve(&s,1,0,0,&out,error,sizeof error));
    assert(out.blend==GP_BLEND_OFF);
    puts("PASS fail-closed OEM material translation");
    return 0;
}
