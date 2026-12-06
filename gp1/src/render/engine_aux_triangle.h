#ifndef GP_ENGINE_AUX_TRIANGLE_H
#define GP_ENGINE_AUX_TRIANGLE_H

#include "engine_geometry.h"

/* OEM 49FA10: four register coordinates, then 12 stack DWORDs beginning
 * immediately after the return address: X2/Y2, three RGB triplets, opacity.
 * The opacity DWORD controls inherited material only; packed vertex alpha
 * is always 255. */
typedef struct {
    uint32_t x0,y0,x1,y1;
    uint32_t stack_words[12];
} gp_engine_aux_triangle_input;
typedef struct {
    gp_render_vertex vertices[3];
    uint32_t indices[3];
    uint32_t opacity_argument;
} gp_engine_aux_triangle;

int gp_engine_decode_aux_triangle_49fa10(
    const gp_engine_aux_triangle_input *input,gp_engine_aux_triangle *out);
int gp_native_aux_triangle_entry(uint32_t x0,uint32_t y0,uint32_t x1,
                                 uint32_t y1,uint32_t stack);
#endif
