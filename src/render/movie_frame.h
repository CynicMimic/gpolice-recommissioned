#ifndef GP_NATIVE_MOVIE_FRAME_H
#define GP_NATIVE_MOVIE_FRAME_H
#include "oem_resources.h"
/* Only the original player's video output is replaced. Its compressed-data
 * decoder, private audio, frame queue, timing, cancellation and cleanup run
 * unchanged. No legacy video object or rendered world enters this module. */
int gp_native_movie_attach(const gp_oem_memory *memory,int scale_to_height);
void gp_native_movie_detach(void); /* before the GL context is destroyed */
int gp_native_movie_active(void);
int gp_native_movie_entry(uint32_t entry,uint32_t eax,uint32_t edx,uint32_t *result);
/* Original RGB8 lookup arithmetic from4D90A0/4D96B4. Planes are top-down,
 * tightly packed Y, Cb and Cr in4:2:0 order; output is opaque RGBA8. */
int gp_movie_frame_rgba(const uint8_t *y,size_t y_bytes,const uint8_t *cb,
                       size_t cb_bytes,const uint8_t *cr,size_t cr_bytes,
                       unsigned width,unsigned height,uint8_t *rgba,size_t rgba_bytes);
#endif
