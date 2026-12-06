#include "engine_material_state.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static gp_engine_initial_input initial_input(uint32_t alpha_id) {
    gp_engine_initial_input in = {0};
    in.state610 = 1;
    in.state628 = 1;
    in.state21 = 7;
    in.stipple_setting = 1;
    in.alpha_state_id = alpha_id;
    in.blend_mode = 4;
    in.primary_src = 5; in.primary_dst = 6;
    in.secondary_src = 9; in.secondary_dst = 10;
    in.state60c = 1;
    in.state618 = 1;
    in.value624 = 0x55aa;
    in.state638 = 1;
    return in;
}

static void run(uint32_t alpha_id, uint32_t profile) {
    gp_engine_initial_input in = initial_input(alpha_id);
    gp_engine_initial_result result;
    gp_engine_material_native_baseline native = {0, 1};
    gp_engine_scene_globals globals = {0};
    gp_engine_material_owner owner, prior;
    gp_engine_scene_input scene = {0};
    gp_engine_scene_result after;
    memset(&owner, 0xa5, sizeof(owner));
    assert(gp_engine_material_initial(&in, &result, NULL, 0));
    globals.mode600 = in.blend_mode;
    globals.state610 = in.state610;
    globals.state628 = in.state628;
    globals.state60c = in.state60c;
    assert(gp_engine_material_owner_begin(&owner, &in, &result, &globals,
                                        profile, &native));
    assert(owner.initialized && owner.state.transition_count ==
           GP_ENGINE_INITIAL_EVENT_COUNT +
           (profile == GP_ENGINE_MATERIAL_NATIVE_ALPHA27 ? 4u : 0u));
    assert(owner.state.perspective == 1 && owner.state.dither == 1);
    assert(owner.state.min_filter == 2 && owner.state.mag_filter == 2);
    assert(owner.state.src_blend == 5 && owner.state.dst_blend == 6);
    assert(owner.state.state8 == 3 && owner.state.state21 == 7);
    assert(owner.state.state34 == 0x55aa);
    assert(owner.current.current_state_word == owner.scene_globals.cache_word);
    assert(owner.desired_state_word == owner.scene_globals.desired_word);
    assert(owner.cache_known == 15);
    if (profile == GP_ENGINE_MATERIAL_NATIVE_ALPHA27) {
        assert(owner.state.alpha_state_id == 27);
        assert(owner.state.alpha_enabled == 0 && owner.state.stipple_enabled == 0);
        assert(owner.state.z_write == 1 && owner.state.device_texture_token == 0);
        assert(gp_engine_material_owner_missing(&owner) == 0);
    } else {
        assert(owner.state.alpha_state_id == alpha_id);
        assert((gp_engine_material_owner_missing(&owner) &
                (GP_MS_TEXTURE | GP_MS_Z_WRITE)) ==
               (GP_MS_TEXTURE | GP_MS_Z_WRITE));
        if (alpha_id == 33)
            assert(gp_engine_material_owner_missing(&owner) & GP_MS_ALPHA);
    }

    prior = owner;
    result.events[2].id = 999;
    assert(!gp_engine_material_owner_begin(&owner, &in, &result, &globals,
                                          profile, &native));
    assert(memcmp(&owner, &prior, sizeof(owner)) == 0);

    scene.before = owner.scene_globals;
    scene.device_mode = 1;
    scene.primary_src = 11; scene.primary_dst = 12;
    scene.secondary_src = 13; scene.secondary_dst = 14;
    scene.descriptor.flags0 = 0x4e; /* mode, filter, perspective, dither */
    scene.descriptor.flags1 = 0x06; /* opacity switch, clamped opacity */
    scene.descriptor.mode = 3;
    scene.descriptor.state17_18 = 0;
    scene.descriptor.state4 = 0;
    scene.descriptor.state26 = 0;
    scene.descriptor.opacity_switch = 1;
    scene.descriptor.opacity = 700;
    assert(gp_engine_material_scene_events(&scene, &after, NULL, 0));
    assert(after.packet_count == 4);
    assert(gp_engine_material_owner_apply_scene(&owner, &scene, &after));
    assert(owner.state.transition_count == prior.state.transition_count + 6);
    assert(owner.state.src_blend == 13 && owner.state.dst_blend == 14);
    assert(owner.state.min_filter == 1 && owner.state.mag_filter == 1);
    assert(owner.state.perspective == 0 && owner.state.dither == 0);
    assert(owner.scene_globals.opacity608 == 255);
    assert(owner.current.current_state_word == after.after.cache_word);
    assert(owner.desired_state_word == after.after.desired_word);

    prior = owner;
    assert(!gp_engine_material_owner_apply_scene(&owner, &scene, &after));
    assert(memcmp(&owner, &prior, sizeof(owner)) == 0);
    scene.before = owner.scene_globals;
    after.packets[0].events[0].id = 999;
    assert(!gp_engine_material_owner_apply_scene(&owner, &scene, &after));
    assert(memcmp(&owner, &prior, sizeof(owner)) == 0);

    scene.device_mode = 0;
    scene.descriptor.flags0 = 0x4e;
    assert(gp_engine_material_scene_events(&scene, &after, NULL, 0));
    assert(after.packet_count == 0);
    assert(gp_engine_material_owner_apply_scene(&owner, &scene, &after));
    assert(owner.state.transition_count == prior.state.transition_count);
}

int main(void) {
    run(27, GP_ENGINE_MATERIAL_SOURCE);
    run(33, GP_ENGINE_MATERIAL_SOURCE);
    run(27, GP_ENGINE_MATERIAL_NATIVE_ALPHA27);
    run(33, GP_ENGINE_MATERIAL_NATIVE_ALPHA27);
    puts("native material owner: four initializer/scene/profile sequences passed");
    return 0;
}
