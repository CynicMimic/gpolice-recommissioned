#ifndef GP_ENGINE_LINE_VARIANTS_H
#define GP_ENGINE_LINE_VARIANTS_H
#include "engine_geometry.h"

/* Original register arguments and stack words following the return address.
 * Indexed entries consume two words (colour index, reserved); gradient entries
 * consume RGB, RGB, then shared alpha. The separate RGB pair is engine_lines. */
typedef struct {
    uint32_t entry;
    uint32_t x0, y0, x1, y1;
    uint32_t arguments[7];
    size_t argument_count;
} gp_engine_line_variant_input;
typedef struct {
    gp_render_vertex vertices[4];
    uint32_t indices[6];
    size_t vertex_count, index_count;
    int triangles, alpha_blend;
} gp_engine_line_variant;

/* Read original palette, viewport origin, coordinate clamp and alpha-enable
 * state through the checked reader. Never inspect legacy graphics buffers. */
int gp_engine_decode_line_variant(const gp_engine_view *view,
                         const gp_engine_line_variant_input *input,
                         gp_engine_line_variant *out,char *error,size_t error_size);
/* Native entry adapter. Original indexed callbacks use RET8 (12 bytes including
 * return address); gradient callbacks use RET28 (32 bytes including return). */
int gp_native_line_variant_entry(uint32_t entry,uint32_t x0,uint32_t y0,
                                uint32_t x1,uint32_t y1,uint32_t stack);
#endif
