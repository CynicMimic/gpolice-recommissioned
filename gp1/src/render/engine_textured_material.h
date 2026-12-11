#ifndef GP_ENGINE_TEXTURED_MATERIAL_H
#define GP_ENGINE_TEXTURED_MATERIAL_H
#include <stddef.h>
#include <stdint.h>

/* An ordered projection of the OEM render-state commands, before the fan.
 * Values are original command values, not a resolved OpenGL material. */
typedef struct {uint32_t id,value;} gp_engine_textured_state_event;
#define GP_ENGINE_TEXTURED_STATE_EVENTS 16
typedef struct {
    uint32_t entry;
    uint32_t polygon_count;
    uint32_t cache_word;               /* OEM 57963C before this callback. */
    uint32_t desired_word;             /* OEM 579644. */
    uint32_t bound_texture;            /* OEM 579640. */
    uint32_t texture_binding;          /* OEM 5694D0 + 24*slot + 8. */
    uint8_t texture_flags5;           /* OEM 5429E0 + 72*index + 5. */
    uint8_t face_flags6;              /* OEM EAX + 6. */
    uint32_t opacity_enabled;         /* OEM 579604. */
    uint32_t opacity;                 /* OEM 579608, for variable entries. */
    uint32_t alpha_capability;        /* OEM 5796A0. */
    uint32_t alpha_state_id;          /* OEM 5429C8, original device choice. */
    uint32_t blend_primary_src;       /* OEM 5429B8. */
    uint32_t blend_primary_dst;       /* OEM 5429BC. */
    uint32_t blend_secondary_src;     /* OEM 5429C0. */
    uint32_t blend_secondary_dst;     /* OEM 5429C4. */
} gp_engine_textured_material_input;
typedef struct {
    gp_engine_textured_state_event events[GP_ENGINE_TEXTURED_STATE_EVENTS];
    size_t event_count;
    uint32_t cache_word;              /* OEM 57963C after this callback. */
    uint32_t bound_texture;           /* OEM 579640 after this callback. */
    uint8_t vertex_alpha;             /* Original prepared vertex A. */
    int emits_fan;
} gp_engine_textured_material_result;

/* The OEM words a textured face's material events read, besides the owner's
 * own words: 579604-579618 (opacity enable, opacity, fog words), 5429B8-5429C4
 * (blend pairs), 5796A0 (alpha capability), the texture record's byte +5 and
 * the texture object's byte +6. Rewrite 3 (11 December 2026): the resident
 * world path reads them straight from guest memory. */
typedef struct {
    uint32_t opacity_fog[6], blend[4], alpha_capability;
    uint8_t texture_flags5, face_flags6;
} gp_engine_material_words;

/* Indexed 499138/499608/49B5E4/49B5F4 and linked
 * 498430/498440/49A668/49A678, including their distinct event order.
 * Preserves untouched/inherited cache bits. No draw-class inference or GL
 * submission occurs here. Count below 3 has no material side effects. */
int gp_engine_textured_material_events(const gp_engine_textured_material_input *in,
    gp_engine_textured_material_result *out,char *error,size_t error_size);
#endif
