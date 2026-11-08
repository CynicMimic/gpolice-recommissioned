#include "engine_material_mode.h"

#include <stdio.h>

int gp_engine_material_mode_select(const gp_engine_material_mode_input *in,
                                   gp_engine_material_mode_result *out,
                                   char *error, size_t error_size) {
    gp_engine_material_mode_result r = {5, 6, 5, 6, 27, 2, 0};
    if (!in || !out || !in->inputs_verified) {
        if (error && error_size)
            snprintf(error, error_size, "Unverified 494068 capability or renderer result");
        return 0;
    }
    /* 4941E8..4941F9: initial feature bit maps to value 2. */
    if (in->capability_d9 & 0x10u) r.stipple_setting = 2;
    /* 494207..494851: the fast alpha pair requires both capabilities and
     * a zero renderer-result token. It adds bit 4 to stipple_setting. */
    if ((in->capability_d9 & 0x10u) &&
        (in->capability_cc & 2u) && (in->capability_d0 & 2u) &&
        in->renderer_result_57969c == 0) {
        r.primary_src = 2;
        r.primary_dst = 2;
        r.stipple_setting |= 4u;
    }
    /* 494226..49488C: alternate alpha state only when bit 0x20 is set
     * and bit 0x10 is clear. */
    if ((in->capability_d9 & 0x20u) && !(in->capability_d9 & 0x10u)) {
        r.alpha_state_id = 33;
        r.stipple_setting = 1;
    }
    if (in->capability_e4 & 8u) r.state21 = 4;
    *out = r;
    if (error && error_size) error[0] = 0;
    return 1;
}
