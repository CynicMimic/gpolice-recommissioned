#ifndef GP_COCKPIT_EXTENSION_H
#define GP_COCKPIT_EXTENSION_H
#include <stdint.h>
int gp_cockpit_extension_enabled(void);
void gp_cockpit_extension_finish(uint32_t transform);
void gp_cockpit_extension_draw(uint32_t record);
#endif
