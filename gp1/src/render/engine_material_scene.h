#ifndef GP_ENGINE_MATERIAL_SCENE_H
#define GP_ENGINE_MATERIAL_SCENE_H

#include <stddef.h>
#include <stdint.h>

typedef struct { uint32_t id, value; } gp_engine_scene_event;
typedef struct {
    gp_engine_scene_event events[2];
    uint32_t event_count;
} gp_engine_scene_packet;

/* 494A18's descriptor bytes and DWORD payloads at +8,+C,+10,+14,+18,
 * +20,+2C,+30,+34,+3C,+40, in that order. */
typedef struct {
    uint8_t flags0, flags1;
    uint32_t mode, opacity_switch, opacity, state17_18, state4;
    uint32_t value618, value624, state26, value62c, value634, value638;
} gp_engine_scene_descriptor;

typedef struct {
    uint32_t cache_word;      /* 57963C, including the second byte 57963D. */
    uint32_t desired_word;    /* 579644, including the second byte 579645. */
    uint32_t mode600, opacity_switch604, opacity608;
    uint32_t state60c, state610, value618, value624, state628;
    uint32_t value62c, value634, value638;
} gp_engine_scene_globals;

typedef struct {
    gp_engine_scene_descriptor descriptor;
    gp_engine_scene_globals before;
    uint32_t device_mode; /* 5429DC; state commands emitted only if 1. */
    uint32_t primary_src, primary_dst; /* 5429B8/BC. */
    uint32_t secondary_src, secondary_dst; /* 5429C0/C4. */
} gp_engine_scene_input;

typedef struct {
    gp_engine_scene_globals after;
    gp_engine_scene_packet packets[4];
    uint32_t packet_count;
} gp_engine_scene_result;

/* Models 494A18's complete non-flush packet and global-state path.
 * The original's 4A0D08/4A08B8 overflow flush is outside this decoder:
 * callers must prove sufficient packet and vertex-buffer space. No physical
 * render state is inferred from the cache. */
int gp_engine_material_scene_events(const gp_engine_scene_input *in,
                                    gp_engine_scene_result *out,
                                    char *error, size_t error_size);

#endif
