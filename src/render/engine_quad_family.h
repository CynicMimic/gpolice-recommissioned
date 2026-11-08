#ifndef GP_ENGINE_QUAD_FAMILY_H
#define GP_ENGINE_QUAD_FAMILY_H

#include "engine_geometry.h"

/* The 49C2D4 callback's register and stack arguments, before any legacy
 * execute-buffer construction. This is an unscaled source-image quad. */
typedef struct {
    int32_t source_x,source_y,width,height;
    int32_t x,y;
    uint8_t alpha;
} gp_engine_direct_quad;

typedef struct {
    gp_engine_face face;
    int blend_enabled;
    int color_key;
} gp_engine_quad_result;

int gp_engine_decode_direct_quad(const gp_engine_direct_quad *input,
                                 const gp_engine_rect *viewport,
                                 unsigned texture_width,unsigned texture_height,
                                 uint32_t texture_flags,int opacity_enabled,
                                 int keyed_alpha_supported,
                                 gp_engine_quad_result *out,char *error,size_t error_size);
/* 49C2D4 hook: EAX/EDX/EBX/ECX and the original argument stack. The
 * integrator consumes return address plus RET16 arguments (esp += 20). */
int gp_native_direct_quad_entry(uint32_t handle,uint32_t sx,uint32_t sy,
                                uint32_t width,uint32_t stack);
typedef struct {
    int32_t source_x,source_y,source_width,source_height;
    int32_t x,y,width,height;
    uint32_t orientation;
    /* 49DA44 uses two packed RGB values. 49D0B4 ignores this array. */
    uint32_t top_rgb,bottom_rgb;
} gp_engine_scaled_quad;
/* The two hardware scaled-image callbacks. 49D0B4 uses uniform white RGB
 * and flag-controlled vertex alpha; 49DA44 uses an opaque colour gradient. */
int gp_engine_decode_scaled_quad(uint32_t entry,const gp_engine_scaled_quad *input,
                                 const gp_engine_rect *viewport,
                                 unsigned texture_width,unsigned texture_height,
                                 uint32_t texture_flags,int opacity_enabled,
                                 int keyed_alpha_supported,
                                 gp_engine_quad_result *out,char *error,size_t error_size);
#endif
