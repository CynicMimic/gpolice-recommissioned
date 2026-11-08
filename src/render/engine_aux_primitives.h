#ifndef GP_ENGINE_AUX_PRIMITIVES_H
#define GP_ENGINE_AUX_PRIMITIVES_H
#include "engine_geometry.h"

typedef struct {
    uint32_t entry;
    uint32_t x,y,width,height; /* 4A00CC scalar registers */
    uint32_t points[4]; /* 49EFC8 copies of original packed signed16 XY words */
    uint32_t arguments[8];
} gp_engine_aux_input;
typedef struct {
    gp_render_vertex vertices[4];
    uint32_t indices[6];
    size_t vertex_count,index_count;
    int alpha_blend;
} gp_engine_aux_primitive;

/* 49EFC8 packed-point quad or4A00CC gradient rectangle, directly from source
 * arguments. No prepared legacy graphics buffers are accepted. */
int gp_engine_decode_aux(const gp_engine_aux_input *input,const gp_engine_rect *viewport,
                         int extend_endpoints,int alpha_enabled,gp_engine_aux_primitive *out,
                         char *error,size_t error_size);
/* 49EFC8: EAX/EDX/EBX/ECX point pointers; stack3words; RET12=>ESP+=16.
 * 4A00CC: EAX=x,EDX=y,EBX=width,ECX=height; stack RGB6a[3],RGB6b[3],
 * horizontal flag,alpha8; RET32=>ESP+=36. Returns0 only without native view. */
int gp_native_aux_primitive_entry(uint32_t entry,uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t stack);
#endif
