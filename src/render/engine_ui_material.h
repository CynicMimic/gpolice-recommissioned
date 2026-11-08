#ifndef GP_ENGINE_UI_MATERIAL_H
#define GP_ENGINE_UI_MATERIAL_H
#include <stddef.h>
#include <stdint.h>

typedef struct { uint32_t id, value; } gp_engine_ui_state_event;
#define GP_ENGINE_UI_STATE_EVENTS 4
typedef struct {
    uint32_t entry;              /* 49C2D4, 49C778, or 49E480. */
    int emits_quad;              /* Determined by the source-backed geometry decoder. */
    uint32_t cache_word;        /* OEM 57963C. */
    uint32_t bound_texture;     /* OEM 579640. */
    uint32_t texture_binding;   /* OEM state slot +8, not the owning handle. */
    uint8_t resource_flags6;    /* OEM resource +6 bit 0. */
    uint32_t opacity_enabled;   /* OEM 579604. */
    uint32_t alpha;             /* Direct/ tinted argument; ignored by 49C778. */
    uint32_t sprite_flags;      /* 49C778 flag word, bit 0; ignored otherwise. */
    uint32_t alpha_capability;  /* OEM 5796A0. */
    uint32_t alpha_state_id;    /* OEM 5429C8: observed 27 or 33. */
} gp_engine_ui_material_input;
typedef struct {
    gp_engine_ui_state_event events[GP_ENGINE_UI_STATE_EVENTS];
    size_t event_count;
    uint32_t cache_word;
    uint32_t bound_texture;
    uint8_t vertex_alpha;
    int emits_quad;
} gp_engine_ui_material_result;

/* Projects ordered original state commands only. Unwritten cache bits and
 * inherited device state remain unchanged/unknown; this is not a GL material. */
int gp_engine_ui_material_events(const gp_engine_ui_material_input *in,
    gp_engine_ui_material_result *out, char *error, size_t error_size);
#endif
