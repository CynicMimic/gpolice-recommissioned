#ifndef GP_BITMAP_TEXT_H
#define GP_BITMAP_TEXT_H
#include "engine_geometry.h"
typedef struct {uint32_t handle;gp_engine_sprite sprite;} gp_bitmap_glyph;
/* Original44C184 glyph selection and spacing, with a bounded native string.
 * Positions are logical engine pixels. Preparation reads original glyph data
 * only; draw uses the native atlas owner and original viewport/opacity rules. */
int gp_bitmap_text_prepare(const gp_engine_view *view,const char *text,int x,int y,
                           unsigned scale,const uint8_t rgba[4],
                           gp_bitmap_glyph *out,size_t capacity,size_t *count);
int gp_bitmap_text_draw(const char *text,int x,int y,unsigned scale,const uint8_t rgba[4]);
#endif
