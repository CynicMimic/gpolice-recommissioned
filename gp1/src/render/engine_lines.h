#ifndef GP_ENGINE_LINES_H
#define GP_ENGINE_LINES_H
#include "engine_geometry.h"
typedef struct {
    int x0,y0,x1,y1;
    uint8_t rgba[4];
    int origin_x,origin_y,width;
    int centre_x,centre_y;
    float away_offset;
    int thick;
} gp_engine_line;
/* OEM endpoint clamping and thick-line geometry; no API packet decoding. */
int gp_engine_decode_line(const gp_engine_line *line,gp_engine_face *out,
                          char *error,size_t error_size);
/* Original495274 /495CA8 entry; four RGBA stack arguments, ret16. */
int gp_native_line_entry(uint32_t x0,uint32_t y0,uint32_t x1,uint32_t y1,
                         uint32_t stack,int thick);
#endif
