#ifndef GP_ENGINE_MATERIAL_INITIAL_H
#define GP_ENGINE_MATERIAL_INITIAL_H

#include <stddef.h>
#include <stdint.h>

typedef struct { uint32_t id, value; } gp_engine_initial_event;
enum { GP_ENGINE_INITIAL_EVENT_COUNT = 18 };

typedef struct {
    uint32_t state610, state628, state21; /* 579610, 579628, 5429CC. */
    uint32_t stipple_setting; /* 5795B8; exactly 1 enables state 33. */
    uint32_t alpha_state_id;   /* 5429C8; normally 27 or 33. */
    uint32_t blend_mode;       /* 579600; exactly 4 selects primary pair. */
    uint32_t primary_src, primary_dst;     /* 5429B8, 5429BC. */
    uint32_t secondary_src, secondary_dst; /* 5429C0, 5429C4. */
    uint32_t state60c, state618, value624, state638;
} gp_engine_initial_input;

typedef struct {
    gp_engine_initial_event events[GP_ENGINE_INITIAL_EVENT_COUNT];
    uint32_t event_count;
    uint32_t current_cache_word;   /* 57963C. */
    uint32_t desired_cache_word;   /* 579644. */
    uint32_t current_texture_token; /* 579640; cache reset, not state 1. */
    uint32_t desired_texture_token; /* 579648. */
} gp_engine_initial_result;

/* Original 4A09D0 command construction and logical cache writes only.
 * It does not prove that any D3D state command reached a physical device,
 * and it does not establish ZWRITEENABLE (state 14). */
int gp_engine_material_initial(const gp_engine_initial_input *in,
                               gp_engine_initial_result *out,
                               char *error, size_t error_size);

#endif
