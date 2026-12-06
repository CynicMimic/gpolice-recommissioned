#ifndef GP_KEYBOARD_CONFIG_H
#define GP_KEYBOARD_CONFIG_H
#include "config.h"
/* Configure before the original game reads its CFG. NULL disables overrides. */
int gp_keyboard_config_check(const GPConfig *config,char *error,size_t size);
void gp_keyboard_configure(const GPConfig *config);
/* Called once after original CFG loading at424D76. Fatal only for an explicitly
 * enabled, invalid override; the original tables remain unchanged on failure. */
void gp_keyboard_config_loaded(void);
/* 0=disabled/no access, 1=applied, -1=invalid/no writes. For tests/diagnostics. */
int gp_keyboard_config_apply(char *error,size_t error_size);
#endif
