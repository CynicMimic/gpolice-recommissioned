#ifndef GP_ENGINE_TINTED_SPRITE_H
#define GP_ENGINE_TINTED_SPRITE_H
#include "engine_geometry.h"
typedef struct {
    gp_engine_face face;
    int blend_enabled,color_key;
} gp_engine_tinted_sprite;
/*49E480: unscaled physical source pixels, integer viewport clipping, raw RGBA.
 * TEX storage bit1 does not rotate this primitive. Keyed alpha support can
 * reenable blending even when the general opacity option is disabled. */
int gp_engine_decode_tinted_sprite(const gp_engine_sprite *input,const gp_engine_rect *viewport,
    unsigned texture_width,unsigned texture_height,uint32_t texture_flags,
    int opacity_enabled,int keyed_alpha_supported,gp_engine_tinted_sprite *out,char *error,size_t error_size);
/* Returns inactive0/handled1. Caller consumes RET28 plus return address(32).
 * EAX handle, EDX sx, EBX sy, ECX width; stack:height,x,y,R,G,B,A. */
int gp_native_tinted_sprite_entry(uint32_t handle,uint32_t sx,uint32_t sy,uint32_t width,uint32_t stack);
#endif
