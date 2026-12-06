#include "engine_material_initial.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    gp_engine_initial_input in = {0};
    gp_engine_initial_result out = {0};
    char error[64];
    in.state610 = 1;
    in.state628 = 1;
    in.stipple_setting = 1;
    in.alpha_state_id = 27;
    in.blend_mode = 4;
    in.primary_src = 2;
    in.primary_dst = 2;
    in.secondary_src = 5;
    in.secondary_dst = 6;
    in.state60c = 1;
    in.state618 = 1;
    in.state638 = 1;
    assert(gp_engine_material_initial(&in, &out, error, sizeof error));
    assert(out.event_count == GP_ENGINE_INITIAL_EVENT_COUNT);
    assert(out.current_cache_word == 0x0b33);
    assert(out.desired_cache_word == out.current_cache_word);
    assert(out.events[11].id == 19 && out.events[11].value == 2);
    assert(out.events[12].id == 20 && out.events[12].value == 2);
    assert(out.events[8].id == 33 && out.events[8].value == 1);
    assert(out.events[17].id == 2 && out.events[17].value == 1);
    gp_engine_initial_result prior = out;
    assert(!gp_engine_material_initial(NULL, &out, error, sizeof error));
    assert(memcmp(&prior, &out, sizeof out) == 0);
    puts("PASS 4A09D0 initial material unit");
    return 0;
}
