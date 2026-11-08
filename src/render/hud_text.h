#ifndef GP_HUD_TEXT_H
#define GP_HUD_TEXT_H
#include <stdint.h>
void gp_hud_text_configure(int enabled,unsigned stroke_percent);
/* Original44C184 string entry, green/blue/effect stack words, ret12. Returns0
 * for explicit original bitmap behavior or unsupported native text layout. */
int gp_hud_text_entry(uint32_t string,uint32_t x,uint32_t y,uint32_t red,uint32_t stack);
#endif
