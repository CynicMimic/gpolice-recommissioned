#ifndef GP_ENGINE_GENERAL_POLYGON_H
#define GP_ENGINE_GENERAL_POLYGON_H

#include "engine_geometry.h"
#include "engine_material_state.h"

/* Pure reached count 0–256 path of 49F330. `texture_scale_*` and
 * `texture_offset_*` are the original float-rounded registration/slot
 * transforms; all ones/zeros for EAX+8==0. This decoder does not model the
 * registration lifetime or material packets. */
typedef struct {
    gp_engine_face face;
    uint32_t source_vertex_addresses[GP_ENGINE_FACE_VERTICES];
    uint32_t zero_depth_count;
    uint32_t source_count;
    uint32_t line_mode; /* Source count 2 with 57978C nonzero. */
    uint32_t no_draw; /* Source count 0 or 1 still emits its state packet. */
} gp_engine_general_polygon;
int gp_engine_decode_general_polygon_49f330(const gp_engine_view *view,
    uint32_t record_address,int textured,float texture_scale_u,float texture_scale_v,
    float texture_offset_u,float texture_offset_v,
    gp_engine_general_polygon *out,char *error,size_t error_size);
/* GPU path keeps projected XY so raster clipping can interpolate UV and RHW.
 * The exact OEM decoder above retains its source viewport clamps. */
int gp_engine_decode_general_polygon_49f330_for_gpu(const gp_engine_view *view,
    uint32_t record_address,int textured,float texture_scale_u,float texture_scale_v,
    float texture_offset_u,float texture_offset_v,
    gp_engine_general_polygon *out,char *error,size_t error_size);

typedef struct {
    uint32_t flags, requested_device_token, texture_key_flag;
    uint32_t key_option, filter_option, alpha_state_id;
} gp_engine_general_material_input;
typedef struct {
    gp_engine_material_event events[7];
    uint32_t event_count;
} gp_engine_general_material_events;
/* Reached 49F330 command packet, independent of the old execute-buffer flush. */
int gp_engine_general_material_49f330(gp_engine_material_state *state,
    gp_engine_polygon_cache *cache,const gp_engine_general_material_input *input,
    gp_engine_general_material_events *out);
/* Live replacement for original EAX=record call; bridge owns register ABI. */
int gp_native_general_polygon_entry(uint32_t record_address);
#endif
