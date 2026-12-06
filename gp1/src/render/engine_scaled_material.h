#ifndef GP_ENGINE_SCALED_MATERIAL_H
#define GP_ENGINE_SCALED_MATERIAL_H
#include <stddef.h>
#include <stdint.h>

typedef struct { uint32_t id,value; } gp_engine_scaled_state_event;
#define GP_ENGINE_SCALED_STATE_EVENTS 4
typedef struct {
    uint32_t entry;             /* 49D0B4 or 49DA44. */
    int emits_quad;             /* Geometry decoder's clipped output. */
    uint32_t cache_word;       /* OEM 57963C. */
    uint32_t bound_texture;    /* OEM 579640. */
    uint32_t texture_binding;  /* OEM state table +8. */
    uint8_t resource_flags6;   /* Original image descriptor +6. */
    uint32_t opacity_enabled;  /* OEM 579604. */
    uint32_t orientation;      /* Original callback stack flag word. */
    uint32_t alpha_capability; /* OEM 5796A0. */
    uint32_t alpha_state_id;   /* OEM 5429C8: 27 or 33. */
} gp_engine_scaled_material_input;
typedef struct {
    gp_engine_scaled_state_event events[GP_ENGINE_SCALED_STATE_EVENTS];
    size_t event_count;
    uint32_t cache_word,bound_texture;
    uint8_t vertex_alpha;
    int emits_quad;
} gp_engine_scaled_material_result;

/* Ordered OEM state packet and cache projection only; does not resolve
 * inherited device state or submit OpenGL geometry. */
int gp_engine_scaled_material_events(const gp_engine_scaled_material_input *input,
    gp_engine_scaled_material_result *out,char *error,size_t error_size);
#endif
