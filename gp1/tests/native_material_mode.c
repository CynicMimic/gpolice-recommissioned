#include "engine_material_mode.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    gp_engine_material_mode_input in = {0};
    gp_engine_material_mode_result out = {0};
    char error[96];
    assert(!gp_engine_material_mode_select(&in, &out, error, sizeof error));
    in.inputs_verified = 1;
    assert(gp_engine_material_mode_select(&in, &out, error, sizeof error));
    assert(out.primary_src == 5 && out.primary_dst == 6);
    assert(out.secondary_src == 5 && out.secondary_dst == 6);
    assert(out.alpha_state_id == 27 && out.state21 == 2 && out.stipple_setting == 0);
    in.capability_d9 = 0x10;
    in.capability_cc = 2;
    in.capability_d0 = 2;
    in.capability_e4 = 8;
    in.renderer_result_57969c = 0;
    assert(gp_engine_material_mode_select(&in, &out, error, sizeof error));
    assert(out.primary_src == 2 && out.primary_dst == 2);
    assert(out.stipple_setting == 6 && out.state21 == 4);
    in.capability_d9 = 0x20;
    assert(gp_engine_material_mode_select(&in, &out, error, sizeof error));
    assert(out.primary_src == 5 && out.alpha_state_id == 33 && out.stipple_setting == 1);
    gp_engine_material_mode_result prior = out;
    in.inputs_verified = 0;
    assert(!gp_engine_material_mode_select(&in, &out, error, sizeof error));
    assert(memcmp(&prior, &out, sizeof out) == 0);
    puts("PASS 494068 material mode unit");
    return 0;
}
