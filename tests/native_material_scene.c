#include "engine_material_scene.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    gp_engine_scene_input in = {0};
    gp_engine_scene_result out = {0};
    char error[128];
    in.descriptor.flags0 = 2 | 4 | 8 | 0x40;
    in.descriptor.flags1 = 2 | 4;
    in.descriptor.mode = 4;
    in.descriptor.opacity_switch = 1;
    in.descriptor.opacity = 300;
    in.descriptor.state17_18 = 1;
    in.descriptor.state4 = 0;
    in.descriptor.state26 = 1;
    in.before.cache_word = 0x1234ab21;
    in.before.desired_word = 0x8765cd00;
    in.device_mode = 1;
    in.primary_src = 2;
    in.primary_dst = 2;
    in.secondary_src = 5;
    in.secondary_dst = 6;
    assert(gp_engine_material_scene_events(&in, &out, error, sizeof error));
    assert(out.packet_count == 4);
    assert(out.packets[0].event_count == 2);
    assert(out.packets[0].events[0].id == 19 && out.packets[0].events[0].value == 2);
    assert(out.packets[0].events[1].id == 20 && out.packets[0].events[1].value == 2);
    assert(out.packets[1].events[0].id == 17 && out.packets[1].events[1].id == 18);
    assert(out.packets[2].events[0].id == 4 && out.packets[2].events[0].value == 0);
    assert(out.packets[3].events[0].id == 26 && out.packets[3].events[0].value == 1);
    assert(out.after.mode600 == 4 && out.after.opacity_switch604 == 1);
    assert(out.after.opacity608 == 255);
    assert((out.after.cache_word & 0x0c00u) == 0x0800u);
    assert((out.after.desired_word & 0x0c00u) == 0x0800u);
    gp_engine_scene_result before = out;
    in.descriptor.flags0 = 1; /* The original has no observed material semantics. */
    assert(!gp_engine_material_scene_events(&in, &out, error, sizeof error));
    assert(memcmp(&out, &before, sizeof out) == 0);
    puts("PASS 494A18 scene decoder unit");
    return 0;
}
