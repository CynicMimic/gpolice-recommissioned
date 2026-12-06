#include "engine_material_scene.h"

#include <stdio.h>
#include <string.h>

static int fail(char *error, size_t size, const char *reason) {
    if (error && size) snprintf(error, size, "%s", reason);
    return 0;
}
static void emit(gp_engine_scene_result *r, uint32_t count,
                 uint32_t first_id, uint32_t first_value,
                 uint32_t second_id, uint32_t second_value) {
    gp_engine_scene_packet *p = &r->packets[r->packet_count++];
    p->event_count = count;
    p->events[0] = (gp_engine_scene_event){first_id, first_value};
    if (count == 2) p->events[1] =
        (gp_engine_scene_event){second_id, second_value};
}
static uint32_t second_byte(uint32_t word) { return (word >> 8) & 255u; }
static uint32_t put_second_byte(uint32_t word, uint32_t byte) {
    return (word & ~0xff00u) | ((byte & 255u) << 8);
}

int gp_engine_material_scene_events(const gp_engine_scene_input *in,
                                    gp_engine_scene_result *out,
                                    char *error, size_t error_size) {
    gp_engine_scene_result r;
    const gp_engine_scene_descriptor *d;
    gp_engine_scene_globals *g;
    if (!in || !out) return fail(error, error_size, "Missing 494A18 input");
    d = &in->descriptor;
    if ((d->flags0 & ~(uint8_t)0xeeu) ||
        (d->flags1 & ~(uint8_t)0x3eu))
        return fail(error, error_size, "Unsupported 494A18 descriptor flags");
    memset(&r, 0, sizeof(r));
    r.after = in->before;
    g = &r.after;
    /* 494BDE..494C91: mode is copied even when the device-mode gate is off. */
    if (d->flags0 & 2u) {
        g->mode600 = d->mode;
        if (in->device_mode == 1) {
            uint32_t current = second_byte(g->cache_word) & ~0x0cu;
            uint32_t desired = second_byte(g->desired_word) & ~0x0cu;
            const int primary = d->mode == 4;
            current |= primary ? 8u : 4u;
            desired |= primary ? 8u : 4u;
            g->cache_word = put_second_byte(g->cache_word, current);
            g->desired_word = put_second_byte(g->desired_word, desired);
            emit(&r, 2, 19, primary ? in->primary_src : in->secondary_src,
                 20, primary ? in->primary_dst : in->secondary_dst);
        }
    }
    if (d->flags1 & 2u) g->opacity_switch604 = d->opacity_switch;
    if (d->flags1 & 4u) g->opacity608 = d->opacity > 255 ? 255 : d->opacity;
    /* 494A5B..494AC6: state 17 and 18 share one two-event packet. */
    if (d->flags0 & 4u) {
        g->state60c = d->state17_18;
        if (in->device_mode == 1) {
            int enabled = (d->state17_18 & 1u) != 0;
            uint32_t high = second_byte(g->cache_word);
            high = enabled ? high | 3u : high & ~3u;
            g->cache_word = put_second_byte(g->cache_word, high);
            emit(&r, 2, 17, enabled ? 2u : 1u,
                 18, enabled ? 2u : 1u);
        }
    }
    /* 494AD2..494B11: state 4 and cache bit 0. */
    if (d->flags0 & 8u) {
        g->state610 = d->state4;
        if (in->device_mode == 1) {
            uint32_t value = d->state4 & 1u;
            g->cache_word = value ? g->cache_word | 1u : g->cache_word & ~1u;
            emit(&r, 1, 4, value, 0, 0);
        }
    }
    if (d->flags0 & 0x40u) {
        g->state628 = d->state26;
        if (in->device_mode == 1) {
            uint32_t value = d->state26 & 1u;
            g->cache_word = value ? g->cache_word | 0x20u : g->cache_word & ~0x20u;
            emit(&r, 1, 26, value, 0, 0);
        }
    }
    if (d->flags0 & 0x20u) g->value618 = d->value618;
    if (d->flags1 & 8u) g->value624 = d->value624;
    if (d->flags0 & 0x80u) g->value62c = d->value62c;
    if (d->flags1 & 0x10u) g->value634 = d->value634;
    if (d->flags1 & 0x20u) g->value638 = d->value638;
    *out = r;
    if (error && error_size) error[0] = 0;
    return 1;
}
