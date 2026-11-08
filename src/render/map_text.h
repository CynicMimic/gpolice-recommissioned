#ifndef GP_MAP_TEXT_H
#define GP_MAP_TEXT_H
#include <stdint.h>
void gp_map_text_configure(int enabled);
int gp_map_text_width(uint32_t string,uint32_t *width);
int gp_map_text_entry(uint32_t string,uint32_t x,uint32_t y,uint32_t red,
                      uint32_t stack,int clipped);
/* Replace only30 original icon/layout scale loads. Native font UV selector
 * remains unchanged, and disabled/reference paths return original verbatim. */
uint32_t gp_map_scale_word(uint32_t original,int layout);
#endif
