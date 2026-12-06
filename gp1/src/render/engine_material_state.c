#include "engine_material_state.h"

#include <string.h>

enum { GP_MS_REQUIRED = GP_MS_TEXTURE | GP_MS_Z_TEST | GP_MS_Z_WRITE |
        GP_MS_SRC_BLEND | GP_MS_DST_BLEND | GP_MS_ALPHA |
        GP_MS_STIPPLE | GP_MS_COLOR_KEY | GP_MS_SHADE };

int gp_engine_material_begin(gp_engine_material_state *state,
                             const gp_engine_material_setup *setup) {
    gp_engine_material_state next;
    if (!state || !setup ||
        (setup->alpha_state_id != 27 && setup->alpha_state_id != 33) ||
        setup->initial_stipple > 1) return 0;
    memset(&next, 0, sizeof(next));
    next.alpha_state_id = setup->alpha_state_id;
    next.z_test = 0; /* 4A0A0B..4A0A16 */
    next.shade_mode = 2; /* 4A09FB..4A0A04 */
    next.src_blend = setup->src_blend; /* 4A0B0E..4A0B2C */
    next.dst_blend = setup->dst_blend; /* 4A0B3D..4A0B55 */
    next.stipple_enabled = setup->alpha_state_id == 33 ? 0 :
                           setup->initial_stipple; /* 4A0ABF or 4A0C4E */
    next.color_key_enabled = 0; /* 4A0AD3..4A0ADC */
    next.known = GP_MS_Z_TEST | GP_MS_SRC_BLEND | GP_MS_DST_BLEND |
                 GP_MS_STIPPLE | GP_MS_COLOR_KEY | GP_MS_SHADE;
    if (setup->alpha_state_id == 27) next.known |= GP_MS_ALPHA;
    /* 4A0A3F resets the OEM cache, but does not issue TEXTUREHANDLE=0. */
    *state = next;
    return 1;
}

int gp_engine_material_apply(gp_engine_material_state *state,
                             uint32_t render_state_id, uint32_t value) {
    uint32_t bit;
    uint32_t *field;
    if (!state) return 0;
    switch (render_state_id) {
    case 1:  bit = GP_MS_TEXTURE; field = &state->device_texture_token; break;
    case 2:  bit = GP_MS_STATE2; field = &state->state2; break;
    case 4:  bit = GP_MS_PERSPECTIVE; field = &state->perspective; break;
    case 7:  bit = GP_MS_Z_TEST; field = &state->z_test; break;
    case 8:  bit = GP_MS_STATE8; field = &state->state8; break;
    case 9:  bit = GP_MS_SHADE; field = &state->shade_mode; break;
    case 14: bit = GP_MS_Z_WRITE; field = &state->z_write; break;
    case 17: bit = GP_MS_MIN_FILTER; field = &state->min_filter; break;
    case 18: bit = GP_MS_MAG_FILTER; field = &state->mag_filter; break;
    case 19: bit = GP_MS_SRC_BLEND; field = &state->src_blend; break;
    case 20: bit = GP_MS_DST_BLEND; field = &state->dst_blend; break;
    case 21: bit = GP_MS_STATE21; field = &state->state21; break;
    case 22: bit = GP_MS_STATE22; field = &state->state22; break;
    case 26: bit = GP_MS_DITHER; field = &state->dither; break;
    case 27: bit = GP_MS_ALPHA; field = &state->alpha_enabled; break;
    case 28: bit = GP_MS_STATE28; field = &state->state28; break;
    case 29: bit = GP_MS_STATE29; field = &state->state29; break;
    case 33: bit = GP_MS_STIPPLE; field = &state->stipple_enabled; break;
    case 34: bit = GP_MS_STATE34; field = &state->state34; break;
    case 41: bit = GP_MS_COLOR_KEY; field = &state->color_key_enabled; break;
    default: return 0;
    }
    if ((bit == GP_MS_Z_TEST || bit == GP_MS_Z_WRITE ||
         bit == GP_MS_ALPHA || bit == GP_MS_STIPPLE ||
         bit == GP_MS_COLOR_KEY || bit == GP_MS_PERSPECTIVE ||
         bit == GP_MS_DITHER || bit == GP_MS_STATE28 ||
         bit == GP_MS_STATE2) && value > 1) return 0;
    *field = value;
    state->known |= bit;
    ++state->transition_count;
    return 1;
}

uint32_t gp_engine_material_missing(const gp_engine_material_state *state) {
    return state ? GP_MS_REQUIRED & ~state->known : GP_MS_REQUIRED;
}

/* Verify that the supplied packet is the complete initializer projection.
 * This keeps owner_begin atomic even if a caller passes a partial result. */
static int initial_result_matches(const gp_engine_initial_input *in,
                                  const gp_engine_initial_result *r) {
    uint32_t ids[GP_ENGINE_INITIAL_EVENT_COUNT] = {
        8, 9, 7, 29, 22, 4, 26, 21, 33, 41, 0,
        19, 20, 17, 18, 28, 34, 2
    };
    uint32_t values[GP_ENGINE_INITIAL_EVENT_COUNT];
    uint32_t cache = 2;
    const int primary = in->blend_mode == 4;
    ids[10] = in->alpha_state_id;
    values[0] = 3; values[1] = 2; values[2] = 0;
    values[3] = 0; values[4] = 1;
    values[5] = in->state610 & 1u;
    values[6] = in->state628 & 1u;
    values[7] = in->state21;
    values[8] = in->stipple_setting == 1;
    values[9] = 0; values[10] = 0;
    values[11] = primary ? in->primary_src : in->secondary_src;
    values[12] = primary ? in->primary_dst : in->secondary_dst;
    values[13] = (in->state60c & 1u) ? 2 : 1;
    values[14] = values[13];
    values[15] = in->state618 == 1;
    values[16] = in->value624;
    values[17] = in->state638 == 1;
    if (values[5]) cache |= 1u;
    if (values[6]) cache |= 0x20u;
    if (values[8]) cache |= 0x10u;
    cache |= primary ? 0x800u : 0x400u;
    if (in->state60c & 1u) cache |= 0x300u;
    if (r->event_count != GP_ENGINE_INITIAL_EVENT_COUNT ||
        r->current_cache_word != cache || r->desired_cache_word != cache ||
        r->current_texture_token != 0 || r->desired_texture_token != 0)
        return 0;
    for (uint32_t i = 0; i < GP_ENGINE_INITIAL_EVENT_COUNT; ++i)
        if (r->events[i].id != ids[i] || r->events[i].value != values[i])
            return 0;
    return 1;
}

int gp_engine_material_owner_begin(gp_engine_material_owner *owner,
    const gp_engine_initial_input *input,
    const gp_engine_initial_result *result,
    const gp_engine_scene_globals *globals,
    uint32_t profile, const gp_engine_material_native_baseline *native) {
    gp_engine_material_owner next;
    if (!owner || !input || !result || !globals ||
        (input->alpha_state_id != 27 && input->alpha_state_id != 33) ||
        (profile != GP_ENGINE_MATERIAL_SOURCE &&
         profile != GP_ENGINE_MATERIAL_NATIVE_ALPHA27) ||
        (profile == GP_ENGINE_MATERIAL_NATIVE_ALPHA27 &&
         (!native || native->z_write > 1)) ||
        !initial_result_matches(input, result)) return 0;
    memset(&next, 0, sizeof(next));
    next.state.alpha_state_id = input->alpha_state_id;
    for (uint32_t i = 0; i < result->event_count; ++i)
        if (!gp_engine_material_apply(&next.state,
                result->events[i].id, result->events[i].value)) return 0;
    next.current.current_state_word = result->current_cache_word;
    next.current.current_device_texture_token = result->current_texture_token;
    next.desired_state_word = result->desired_cache_word;
    next.desired_device_texture_token = result->desired_texture_token;
    next.scene_globals = *globals;
    next.scene_globals.cache_word = next.current.current_state_word;
    next.scene_globals.desired_word = next.desired_state_word;
    next.cache_known = GP_ENGINE_OWNER_CURRENT_WORD |
        GP_ENGINE_OWNER_DESIRED_WORD | GP_ENGINE_OWNER_CURRENT_TOKEN |
        GP_ENGINE_OWNER_DESIRED_TOKEN;
    next.initialized = 1;
    next.profile = profile;
    if (profile == GP_ENGINE_MATERIAL_NATIVE_ALPHA27) {
        /* Native policy overrides; these are deliberately NOT source events. */
        next.state.alpha_state_id = 27;
        if (!gp_engine_material_apply(&next.state, 27, 0) ||
            !gp_engine_material_apply(&next.state, 33, 0) ||
            !gp_engine_material_apply(&next.state, 1,
                                      native->device_texture_token) ||
            !gp_engine_material_apply(&next.state, 14,
                                      native->z_write)) return 0;
        next.current.current_state_word &= ~0x10u;
        next.desired_state_word &= ~0x10u;
        next.current.current_device_texture_token = native->device_texture_token;
        next.desired_device_texture_token = native->device_texture_token;
        next.scene_globals.cache_word = next.current.current_state_word;
        next.scene_globals.desired_word = next.desired_state_word;
    }
    *owner = next;
    return 1;
}

int gp_engine_material_owner_apply_scene(gp_engine_material_owner *owner,
    const gp_engine_scene_input *input,
    const gp_engine_scene_result *result) {
    gp_engine_material_owner next;
    if (!owner || !input || !result || !owner->initialized ||
        result->packet_count > 4 ||
        memcmp(&input->before, &owner->scene_globals,
               sizeof(input->before)) != 0 ||
        input->before.cache_word != owner->current.current_state_word ||
        input->before.desired_word != owner->desired_state_word) return 0;
    next = *owner;
    for (uint32_t p = 0; p < result->packet_count; ++p) {
        const gp_engine_scene_packet *packet = &result->packets[p];
        if (packet->event_count == 0 || packet->event_count > 2) return 0;
        for (uint32_t e = 0; e < packet->event_count; ++e)
            if (!gp_engine_material_apply(&next.state,
                    packet->events[e].id, packet->events[e].value)) return 0;
    }
    next.scene_globals = result->after;
    next.current.current_state_word = result->after.cache_word;
    next.desired_state_word = result->after.desired_word;
    *owner = next;
    return 1;
}

uint32_t gp_engine_material_owner_missing(const gp_engine_material_owner *owner) {
    enum { REQUIRED = (1u << 20) - 1u };
    if (!owner || !owner->initialized) return REQUIRED;
    return REQUIRED & ~owner->state.known;
}

int gp_engine_material_polygon_variant(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache, uint32_t entry_address,
    uint32_t opacity_switch, gp_engine_polygon_events *events) {
    gp_engine_material_state next_state;
    gp_engine_polygon_cache next_cache;
    gp_engine_polygon_events next_events = {0};
    uint32_t shade_target, alpha_target;
    int enable_variant;
    if (!state || !cache || !events ||
        (state->alpha_state_id != 27 && state->alpha_state_id != 33)) return 0;
    switch (entry_address) {
    case 0x00496530: case 0x004968AC:
    case 0x00496C30: case 0x00496FC4:
        shade_target = 1; break;
    case 0x00497368: case 0x0049777C:
    case 0x00497BAC: case 0x00497FD4:
        shade_target = 2; break;
    default: return 0;
    }
    enable_variant = entry_address == 0x004968AC ||
                     entry_address == 0x00496FC4 ||
                     entry_address == 0x0049777C ||
                     entry_address == 0x00497FD4;
    alpha_target = enable_variant && opacity_switch != 0;
    next_state = *state;
    next_cache = *cache;
    if (next_cache.current_device_texture_token != 0) {
        next_events.events[next_events.event_count++] =
            (gp_engine_material_event){1, 0};
        next_cache.current_device_texture_token = 0;
    }
    if (shade_target == 1 && (next_cache.current_state_word & 2u)) {
        next_events.events[next_events.event_count++] =
            (gp_engine_material_event){9, 1};
        next_cache.current_state_word &= ~2u;
    } else if (shade_target == 2 && !(next_cache.current_state_word & 2u)) {
        next_events.events[next_events.event_count++] =
            (gp_engine_material_event){9, 2};
        next_cache.current_state_word |= 2u;
    }
    if (!enable_variant && (next_cache.current_state_word & 8u)) {
        next_events.events[next_events.event_count++] =
            (gp_engine_material_event){next_state.alpha_state_id, 0};
        next_cache.current_state_word &= ~8u;
    } else if (alpha_target && !(next_cache.current_state_word & 8u)) {
        next_events.events[next_events.event_count++] =
            (gp_engine_material_event){next_state.alpha_state_id, 1};
        next_cache.current_state_word |= 8u;
    }
    for (uint32_t i = 0; i < next_events.event_count; ++i)
        if (!gp_engine_material_apply(&next_state,
                                      next_events.events[i].id,
                                      next_events.events[i].value)) return 0;
    *state = next_state;
    *cache = next_cache;
    *events = next_events;
    return 1;
}

int gp_engine_material_line_variant(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache, uint32_t entry_address,
    uint32_t opacity_switch, uint32_t line_alpha,
    gp_engine_polygon_events *events) {
    gp_engine_material_state next_state;
    gp_engine_polygon_cache next_cache;
    gp_engine_polygon_events next_events = {0};
    uint32_t shade_target;
    if (!state || !cache || !events ||
        (state->alpha_state_id != 27 && state->alpha_state_id != 33)) return 0;
    switch (entry_address) {
    case 0x00495020: case 0x00495274:
    case 0x004958A0: case 0x00495CA8:
        shade_target = 1; break;
    case 0x00495568: case 0x004960BC:
        shade_target = 2; break;
    default: return 0;
    }
    if (entry_address == 0x00495020 || entry_address == 0x004958A0)
        line_alpha = 255;
    next_state = *state;
    next_cache = *cache;
    if (next_cache.current_device_texture_token != 0) {
        next_events.events[next_events.event_count++] =
            (gp_engine_material_event){1, 0};
        next_cache.current_device_texture_token = 0;
    }
    if (shade_target == 1 && (next_cache.current_state_word & 2u)) {
        next_events.events[next_events.event_count++] =
            (gp_engine_material_event){9, 1};
        next_cache.current_state_word &= ~2u;
    } else if (shade_target == 2 && !(next_cache.current_state_word & 2u)) {
        next_events.events[next_events.event_count++] =
            (gp_engine_material_event){9, 2};
        next_cache.current_state_word |= 2u;
    }
    if (opacity_switch == 0 || line_alpha == 255) {
        if (next_cache.current_state_word & 8u) {
            next_events.events[next_events.event_count++] =
                (gp_engine_material_event){next_state.alpha_state_id, 0};
            next_cache.current_state_word &= ~8u;
        }
    } else if (!(next_cache.current_state_word & 8u)) {
        next_events.events[next_events.event_count++] =
            (gp_engine_material_event){next_state.alpha_state_id, 1};
        next_cache.current_state_word |= 8u;
    }
    for (uint32_t i = 0; i < next_events.event_count; ++i)
        if (!gp_engine_material_apply(&next_state,
                                      next_events.events[i].id,
                                      next_events.events[i].value)) return 0;
    *state = next_state;
    *cache = next_cache;
    *events = next_events;
    return 1;
}

int gp_engine_material_sprite_49e9f0(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache, uint32_t requested_device_texture_token,
    uint32_t opacity_switch, uint32_t alpha_argument,
    uint32_t texture_key_flag, uint32_t key_option,
    gp_engine_polygon_events *events) {
    gp_engine_material_state next_state;
    gp_engine_polygon_cache next_cache;
    gp_engine_polygon_events next_events = {0};
    if (!state || !cache || !events ||
        (state->alpha_state_id != 27 && state->alpha_state_id != 33)) return 0;
    next_state = *state;
    next_cache = *cache;
    if (next_cache.current_device_texture_token != requested_device_texture_token) {
        next_events.events[next_events.event_count++] =
            (gp_engine_material_event){1, requested_device_texture_token};
        next_cache.current_device_texture_token = requested_device_texture_token;
    }
    if (next_cache.current_state_word & 2u) {
        next_events.events[next_events.event_count++] =
            (gp_engine_material_event){9, 1};
        next_cache.current_state_word &= ~2u;
    }
    if (opacity_switch == 0 || alpha_argument == 255) {
        if (next_cache.current_state_word & 8u) {
            next_events.events[next_events.event_count++] =
                (gp_engine_material_event){next_state.alpha_state_id, 0};
            next_cache.current_state_word &= ~8u;
        }
    } else if (!(next_cache.current_state_word & 8u)) {
        next_events.events[next_events.event_count++] =
            (gp_engine_material_event){next_state.alpha_state_id, 1};
        next_cache.current_state_word |= 8u;
    }
    if (texture_key_flag & 1u) {
        if (key_option == 0) {
            if (!(next_cache.current_state_word & 4u)) {
                next_events.events[next_events.event_count++] =
                    (gp_engine_material_event){41, 1};
                next_cache.current_state_word |= 4u;
            }
        } else if (!(next_cache.current_state_word & 8u)) {
            next_events.events[next_events.event_count++] =
                (gp_engine_material_event){next_state.alpha_state_id, 1};
            next_cache.current_state_word |= 8u;
        }
    }
    for (uint32_t i = 0; i < next_events.event_count; ++i)
        if (!gp_engine_material_apply(&next_state,
                                      next_events.events[i].id,
                                      next_events.events[i].value)) return 0;
    *state = next_state;
    *cache = next_cache;
    *events = next_events;
    return 1;
}

int gp_engine_material_rectangle_49fd04(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache, uint32_t reached_state_packet,
    uint32_t opacity_switch, uint32_t alpha_argument,
    gp_engine_polygon_events *events) {
    gp_engine_material_state next_state;
    gp_engine_polygon_cache next_cache;
    gp_engine_polygon_events next_events = {0};
    if (!state || !cache || !events ||
        (state->alpha_state_id != 27 && state->alpha_state_id != 33)) return 0;
    next_state = *state;
    next_cache = *cache;
    if (reached_state_packet) {
        if (next_cache.current_device_texture_token != 0) {
            next_events.events[next_events.event_count++] =
                (gp_engine_material_event){1, 0};
            next_cache.current_device_texture_token = 0;
        }
        if (!(next_cache.current_state_word & 2u)) {
            next_events.events[next_events.event_count++] =
                (gp_engine_material_event){9, 2};
            next_cache.current_state_word |= 2u;
        }
        if (opacity_switch == 0 || alpha_argument == 255) {
            if (next_cache.current_state_word & 8u) {
                next_events.events[next_events.event_count++] =
                    (gp_engine_material_event){next_state.alpha_state_id, 0};
                next_cache.current_state_word &= ~8u;
            }
        } else if (!(next_cache.current_state_word & 8u)) {
            next_events.events[next_events.event_count++] =
                (gp_engine_material_event){next_state.alpha_state_id, 1};
            next_cache.current_state_word |= 8u;
        }
    }
    for (uint32_t i = 0; i < next_events.event_count; ++i)
        if (!gp_engine_material_apply(&next_state,
                                      next_events.events[i].id,
                                      next_events.events[i].value)) return 0;
    *state = next_state;
    *cache = next_cache;
    *events = next_events;
    return 1;
}

int gp_engine_material_aux_variant(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache, uint32_t entry_address,
    uint32_t reached_state_packet, uint32_t opacity_switch,
    uint32_t alpha_argument, gp_engine_polygon_events *events) {
    if (entry_address != 0x0049EFC8 && entry_address != 0x004A00CC)
        return 0;
    if (entry_address == 0x0049EFC8 && !reached_state_packet)
        return 0;
    return gp_engine_material_rectangle_49fd04(state, cache,
        reached_state_packet, opacity_switch, alpha_argument, events);
}

int gp_engine_material_aux_triangle_49fa10(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache, uint32_t opacity_switch,
    uint32_t alpha_argument, gp_engine_polygon_events *events) {
    gp_engine_material_state next_state;
    gp_engine_polygon_cache next_cache;
    gp_engine_polygon_events next_events = {0};
    if (!state || !cache || !events ||
        (state->alpha_state_id != 27 && state->alpha_state_id != 33)) return 0;
    next_state = *state;
    next_cache = *cache;
    if (!(next_cache.current_state_word & 2u)) {
        next_events.events[next_events.event_count++] =
            (gp_engine_material_event){9, 2};
        next_cache.current_state_word |= 2u;
    }
    if (!opacity_switch || alpha_argument == 255) {
        if (next_cache.current_state_word & 8u) {
            next_events.events[next_events.event_count++] =
                (gp_engine_material_event){state->alpha_state_id, 0};
            next_cache.current_state_word &= ~8u;
        }
    } else if (!(next_cache.current_state_word & 8u)) {
        next_events.events[next_events.event_count++] =
            (gp_engine_material_event){state->alpha_state_id, 1};
        next_cache.current_state_word |= 8u;
    }
    for (uint32_t i = 0; i < next_events.event_count; ++i)
        if (!gp_engine_material_apply(&next_state,
                next_events.events[i].id, next_events.events[i].value)) return 0;
    *state = next_state;
    *cache = next_cache;
    *events = next_events;
    return 1;
}

int gp_engine_material_image_4a6900(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache, uint32_t route,
    uint32_t creation_complete,
    uint32_t background_device_token, const uint32_t tile_device_tokens[6],
    gp_engine_image_events *events) {
    gp_engine_material_state next_state;
    gp_engine_polygon_cache next_cache;
    gp_engine_image_events next_events = {0};
    if (!state || !cache || !events ||
        route > GP_IMAGE_MATERIAL_POST_CREATE ||
        (route != GP_IMAGE_MATERIAL_NO_DRAW && !tile_device_tokens) ||
        (route == GP_IMAGE_MATERIAL_POST_CREATE && !creation_complete) ||
        (state->alpha_state_id != 27 && state->alpha_state_id != 33)) return 0;
    next_state = *state;
    next_cache = *cache;
    if (route != GP_IMAGE_MATERIAL_NO_DRAW) {
        next_events.events[next_events.event_count++] =
            (gp_engine_material_event){1, background_device_token};
        next_cache.current_device_texture_token = background_device_token;
        for (uint32_t tile = 0; tile < 6; ++tile) {
            next_events.events[next_events.event_count++] =
                (gp_engine_material_event){1, tile_device_tokens[tile]};
            next_events.events[next_events.event_count++] =
                (gp_engine_material_event){next_state.alpha_state_id, 0};
            next_events.events[next_events.event_count++] =
                (gp_engine_material_event){9, 1};
            next_cache.current_device_texture_token = tile_device_tokens[tile];
            next_cache.current_state_word &= ~0xAu;
        }
    }
    for (uint32_t i = 0; i < next_events.event_count; ++i)
        if (!gp_engine_material_apply(&next_state,
                                      next_events.events[i].id,
                                      next_events.events[i].value)) return 0;
    *state = next_state;
    *cache = next_cache;
    *events = next_events;
    return 1;
}

int gp_engine_material_apply_ui_result(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache,
    const gp_engine_ui_material_input *input,
    const gp_engine_ui_material_result *result) {
    gp_engine_material_state next_state;
    gp_engine_polygon_cache next_cache;
    if (!state || !cache || !input || !result ||
        (input->entry != 0x0049C2D4 && input->entry != 0x0049C778 &&
         input->entry != 0x0049E480) ||
        (state->alpha_state_id != 27 && state->alpha_state_id != 33) ||
        input->alpha_state_id != state->alpha_state_id ||
        input->cache_word != cache->current_state_word ||
        input->bound_texture != cache->current_device_texture_token ||
        result->event_count > GP_ENGINE_UI_STATE_EVENTS ||
        !!result->emits_quad != !!input->emits_quad) return 0;
    next_state = *state;
    next_cache = *cache;
    for (size_t i = 0; i < result->event_count; ++i)
        if (!gp_engine_material_apply(&next_state,
                                      result->events[i].id,
                                      result->events[i].value)) return 0;
    next_cache.current_state_word = result->cache_word;
    next_cache.current_device_texture_token = result->bound_texture;
    *state = next_state;
    *cache = next_cache;
    return 1;
}
