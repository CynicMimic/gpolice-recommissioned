#ifndef GP_ENGINE_RECTANGLE_H
#define GP_ENGINE_RECTANGLE_H
#include "engine_geometry.h"

/* Original49FD04 register words and four stack arguments. Coordinates and
 * dimensions retain signed32 arithmetic; colour arguments are RGB6 + alpha8. */
typedef struct {
    uint32_t x,y,width,height;
    uint32_t rgba[4];
} gp_engine_rectangle_input;
typedef struct {
    gp_render_vertex vertices[4];
    uint32_t indices[6];
    size_t vertex_count,index_count;
    int alpha_blend;
} gp_engine_rectangle;

/* Pure source-argument decoder. viewport is the original rectangle at
 * surface+12, with origin+8/+12 and width+24/height+28. extend_endpoints is
 * original57969C!=0, alpha_enabled is original579604!=0. No legacy prepared
 * vertices, packets, renderer object or global graphics cache is consumed. */
int gp_engine_decode_rectangle(const gp_engine_rectangle_input *input,
                              const gp_engine_rect *viewport,int extend_endpoints,
                              int alpha_enabled,gp_engine_rectangle *out,
                              char *error,size_t error_size);
/* EAX=x, EDX=y, EBX=width, ECX=height; stack+4/+8/+12 RGB6, +16 alpha8.
 * Original RET16: the caller hook advances ESP by20, including return address.
 * Returns0 only when no native engine frame owns this call. */
int gp_native_rectangle_entry(uint32_t x,uint32_t y,uint32_t width,uint32_t height,uint32_t stack);
#endif
