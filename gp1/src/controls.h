#ifndef GP_CONTROLS_H
#define GP_CONTROLS_H
#include <stdint.h>
#include "config.h"
void gp_controls_configure(const GPConfig *config);
void gp_controls_init(const char *save);
void gp_controls_poll(uint32_t result);
void gp_controls_apply(uint32_t mask);
void gp_controls_menu(void);
uint32_t gp_controls_pause_key(uint32_t original,int down);
int gp_controls_decode_none(uint32_t token,uint32_t table,uint32_t count);
uint32_t gp_controls_encode_none(uint32_t fallback,uint32_t scan,uint32_t end,uint32_t count);
#endif
