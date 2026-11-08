#ifndef GP_ENGINE_MATERIAL_STATE_H
#define GP_ENGINE_MATERIAL_STATE_H

#include <stdint.h>
#include "engine_ui_material.h"
#include "engine_material_initial.h"
#include "engine_material_scene.h"

/* Logical D3D state, not a GL material or a native texture resource. */
enum {
    GP_MS_TEXTURE = 1u << 0, GP_MS_Z_TEST = 1u << 1,
    GP_MS_Z_WRITE = 1u << 2, GP_MS_SRC_BLEND = 1u << 3,
    GP_MS_DST_BLEND = 1u << 4, GP_MS_ALPHA = 1u << 5,
    GP_MS_STIPPLE = 1u << 6, GP_MS_COLOR_KEY = 1u << 7,
    GP_MS_SHADE = 1u << 8,
    GP_MS_PERSPECTIVE = 1u << 9, GP_MS_MIN_FILTER = 1u << 10,
    GP_MS_MAG_FILTER = 1u << 11, GP_MS_DITHER = 1u << 12,
    GP_MS_STATE8 = 1u << 13, GP_MS_STATE29 = 1u << 14,
    GP_MS_STATE22 = 1u << 15, GP_MS_STATE21 = 1u << 16,
    GP_MS_STATE28 = 1u << 17,
    GP_MS_STATE34 = 1u << 18, GP_MS_STATE2 = 1u << 19
};

typedef struct {
    /* State ID 1 device binding token; NOT the registration's stable +0
     * owning resource handle used by the native texture cache. */
    uint32_t device_texture_token, z_test, z_write, src_blend, dst_blend;
    uint32_t alpha_enabled, stipple_enabled, color_key_enabled, shade_mode;
    uint32_t perspective, min_filter, mag_filter, dither;
    uint32_t state8, state29, state22, state21;
    uint32_t state28, state34, state2;
    uint32_t known;
    uint32_t alpha_state_id; /* Original 5429C8: 27 or 33. */
    uint64_t transition_count;
} gp_engine_material_state;

typedef struct {
    uint32_t alpha_state_id; /* 27: alpha blend; 33: stippled alpha. */
    uint32_t src_blend, dst_blend; /* Exact mode-selected 5429B8..C4 pair. */
    uint32_t initial_stipple; /* Whether 5795B8 equals 1. */
} gp_engine_material_setup;

/* Returns 0 for invalid setup and leaves the destination unchanged. Source
 * setup is 4A09D0: ZENABLE=0, SHADEMODE=2, COLORKEY=0, selected alpha=0.
 * Physical texture binding and ZWRITEENABLE are not established there. */
int gp_engine_material_begin(gp_engine_material_state *state,
                             const gp_engine_material_setup *setup);

/* Apply a render-state command in the exact order emitted by the original.
 * Unknown state IDs or invalid boolean values fail without changing state. */
int gp_engine_material_apply(gp_engine_material_state *state,
                             uint32_t render_state_id, uint32_t value);

/* A draw is resolvable only after every material field is known. Even then
 * translation must separately resolve the owning resource from OEM registration. */
uint32_t gp_engine_material_missing(const gp_engine_material_state *state);

typedef struct { uint32_t id, value; } gp_engine_material_event;
typedef struct {
    uint32_t current_state_word; /* OEM 57963C, including preserved high bits. */
    uint32_t current_device_texture_token; /* OEM 579640, not owning +0 resource. */
} gp_engine_polygon_cache;
typedef struct {
    gp_engine_material_event events[4];
    uint32_t event_count;
} gp_engine_polygon_events;

/* Models the reached state tail of one of eight original polygon variants.
 * Caller must prove that the polygon reached its state packet (rather than
 * taking an earlier geometry/culling return). `opacity_switch` is OEM 579604.
 * On success, updates cache and logical state, and returns emitted commands
 * in exact original order. Invalid entry/mode leaves all outputs unchanged. */
int gp_engine_material_polygon_variant(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache, uint32_t entry_address,
    uint32_t opacity_switch, gp_engine_polygon_events *events);

/* Reached state packet of six original line entries. `line_alpha` is the
 * original DWORD alpha argument for RGBA entries; the source compares it
 * against 255 without masking. Indexed entries force 255.
 * The same cache/event record is shared with polygon transitions. */
int gp_engine_material_line_variant(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache, uint32_t entry_address,
    uint32_t opacity_switch, uint32_t line_alpha,
    gp_engine_polygon_events *events);

/* Reached state packet of 49E9F0. `requested_device_texture_token` is
 * texture table record +8, selected by registration +4 and texture metadata
 * +0x44. `texture_key_flag` is registration +6 bit 0; `key_option` is OEM
 * 5796A0. The registration +0 owning resource is separate. */
int gp_engine_material_sprite_49e9f0(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache, uint32_t requested_device_texture_token,
    uint32_t opacity_switch, uint32_t alpha_argument,
    uint32_t texture_key_flag, uint32_t key_option,
    gp_engine_polygon_events *events);

/* 49FD04 direct rectangle. `reached_state_packet` is false when clipping or
 * nonpositive extent returns before vertex and state emission. Caller must
 * derive that from original-compatible geometry; no state is then changed. */
int gp_engine_material_rectangle_49fd04(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache, uint32_t reached_state_packet,
    uint32_t opacity_switch, uint32_t alpha_argument,
    gp_engine_polygon_events *events);

/* The two auxiliary UI callbacks share the rectangle's reached packet.
 * 49EFC8 always reaches it for valid point inputs; 4A00CC can return on
 * clipped/nonpositive rectangle extent before any state command. */
int gp_engine_material_aux_variant(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache, uint32_t entry_address,
    uint32_t reached_state_packet, uint32_t opacity_switch,
    uint32_t alpha_argument, gp_engine_polygon_events *events);

/* 49FA10 inherited-texture triangle: no texture-binding command or cache
 * token write. It ensures shade state 9=2, then toggles selected alpha state
 * from opacity switch and the final DWORD argument. */
int gp_engine_material_aux_triangle_49fa10(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache, uint32_t opacity_switch,
    uint32_t alpha_argument, gp_engine_polygon_events *events);

typedef struct {
    gp_engine_material_event events[19];
    uint32_t event_count;
} gp_engine_image_events;

enum {
    GP_IMAGE_MATERIAL_NO_DRAW = 0,
    GP_IMAGE_MATERIAL_CACHED = 1,
    GP_IMAGE_MATERIAL_POST_CREATE = 2
};

/* 4A6900 six-tile material continuation after the image cache is ready.
 * NO_DRAW is valid only for a proven early no-draw exit. POST_CREATE requires
 * `creation_complete` to be true, meaning the six resource operations returned,
 * the OEM cached flag was set, and all six device tokens are available.
 * `background_device_token` is OEM 5694D8, bound by called 494ED4 before
 * the tile loop. Tile device tokens are OEM 579500 + 4*tile. For an uncached
 * image, the caller must prove creation completed and supplied these tokens;
 * this helper does not perform or assume COM resource creation. */
int gp_engine_material_image_4a6900(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache, uint32_t route,
    uint32_t creation_complete,
    uint32_t background_device_token, const uint32_t tile_device_tokens[6],
    gp_engine_image_events *events);

/* Apply a result from gp_engine_ui_material_events for the three UI hooks.
 * Input cache/mode must match this tracker. The caller owns geometry reachability
 * and must pass the corresponding decoded result; no GL draw is implied. */
int gp_engine_material_apply_ui_result(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache,
    const gp_engine_ui_material_input *input,
    const gp_engine_ui_material_result *result);

/* Session owner for original packet order, both cache snapshots, and scene
 * globals. `known` in state remains authoritative for physical state. */
enum {
    GP_ENGINE_MATERIAL_SOURCE = 0,
    GP_ENGINE_MATERIAL_NATIVE_ALPHA27 = 1
};
enum {
    GP_ENGINE_OWNER_CURRENT_WORD = 1u << 0,
    GP_ENGINE_OWNER_DESIRED_WORD = 1u << 1,
    GP_ENGINE_OWNER_CURRENT_TOKEN = 1u << 2,
    GP_ENGINE_OWNER_DESIRED_TOKEN = 1u << 3
};
typedef struct {
    uint32_t device_texture_token; /* Native state-1 choice, not resource +0. */
    uint32_t z_write;              /* Native state-14 choice: zero or one. */
} gp_engine_material_native_baseline;
typedef struct {
    gp_engine_material_state state;
    gp_engine_polygon_cache current;
    uint32_t desired_state_word; /* 579644. */
    uint32_t desired_device_texture_token; /* 579648. */
    gp_engine_scene_globals scene_globals;
    uint32_t cache_known;
    uint32_t initialized;
    uint32_t profile;
} gp_engine_material_owner;

/* The caller supplies the decoded original result and a same-session globals
 * snapshot. SOURCE replays only source events. NATIVE_ALPHA27 deliberately
 * establishes alpha blending, disables stipple, and uses caller-selected
 * native texture/depth defaults; those defaults are not OEM observations.
 * Failure leaves `owner` untouched. */
int gp_engine_material_owner_begin(gp_engine_material_owner *owner,
    const gp_engine_initial_input *input,
    const gp_engine_initial_result *result,
    const gp_engine_scene_globals *globals,
    uint32_t profile, const gp_engine_material_native_baseline *native);

/* Applies all scene packets in order after checking the input baseline
 * against owned globals. Also owns the copied non-command globals. */
int gp_engine_material_owner_apply_scene(gp_engine_material_owner *owner,
    const gp_engine_scene_input *input,
    const gp_engine_scene_result *result);

/* Full-feature material validity, distinct from the legacy subset helper. */
uint32_t gp_engine_material_owner_missing(const gp_engine_material_owner *owner);

#endif
