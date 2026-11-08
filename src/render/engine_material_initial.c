#include "engine_material_initial.h"

#include <stdio.h>
#include <string.h>

static void emit(gp_engine_initial_result *r, uint32_t id, uint32_t value) {
    r->events[r->event_count++] = (gp_engine_initial_event){id, value};
}

int gp_engine_material_initial(const gp_engine_initial_input *in,
                               gp_engine_initial_result *out,
                               char *error, size_t error_size) {
    gp_engine_initial_result r;
    uint32_t cache = 2;
    const int primary = in && in->blend_mode == 4;
    if (!in || !out) {
        if (error && error_size) snprintf(error, error_size, "Missing 4A09D0 input");
        return 0;
    }
    memset(&r, 0, sizeof(r));
    /* The packet at 4A09DB has exactly 18 ordered state/value pairs. */
    emit(&r, 8, 3);          /* 4A09EB..4A09F4 */
    emit(&r, 9, 2);          /* 4A09FB..4A0A04 */
    emit(&r, 7, 0);          /* 4A0A0B..4A0A16 */
    emit(&r, 29, 0);         /* 4A0A19..4A0A2D */
    emit(&r, 22, 1);         /* 4A0A36..4A0A4B */
    if (in->state610 & 1u) cache |= 1u;
    emit(&r, 4, in->state610 & 1u); /* 4A0A55..4A0C28 */
    if (in->state628 & 1u) cache |= 0x20u;
    emit(&r, 26, in->state628 & 1u); /* 4A0A6F..4A0C43 */
    emit(&r, 21, in->state21);       /* 4A0A9C..4A0AA2 */
    if (in->stipple_setting == 1) cache |= 0x10u;
    emit(&r, 33, in->stipple_setting == 1); /* 4A0ABF..4A0C65 */
    emit(&r, 41, 0);                 /* 4A0AD3..4A0ADC */
    emit(&r, in->alpha_state_id, 0); /* 4A0AFC..4A0B08 */
    if (primary) cache |= 0x800u;
    else cache |= 0x400u;
    emit(&r, 19, primary ? in->primary_src : in->secondary_src);
    emit(&r, 20, primary ? in->primary_dst : in->secondary_dst);
    if (in->state60c & 1u) cache |= 0x300u;
    emit(&r, 17, (in->state60c & 1u) ? 2 : 1);
    emit(&r, 18, (in->state60c & 1u) ? 2 : 1);
    emit(&r, 28, in->state618 == 1);
    emit(&r, 34, in->value624);
    emit(&r, 2, in->state638 == 1);
    r.current_cache_word = cache;
    r.desired_cache_word = cache; /* 4A0C01 */
    /* 4A0A3F sets 579640=0; 4A0C0B snapshots it as 579648. */
    *out = r;
    if (error && error_size) error[0] = 0;
    return 1;
}
