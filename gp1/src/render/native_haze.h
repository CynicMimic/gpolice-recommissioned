#ifndef GP_NATIVE_HAZE_H
#define GP_NATIVE_HAZE_H
#include "native_render.h"
void gp_native_haze_configure(int mode);
void gp_native_haze_prepare(int world);
int gp_native_distance_active(void);
int gp_native_haze_replaced(void);
/* Retain a far-centred face while any vertex is inside the configured range.
 * base=0: pointer list; otherwise unsigned 16-bit indices into 32-byte vertices. */
int gp_native_haze_keep_polygon(uint32_t list,unsigned count,uint32_t base);
#endif
