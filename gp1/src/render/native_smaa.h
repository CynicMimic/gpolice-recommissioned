#ifndef GP_NATIVE_SMAA_H
#define GP_NATIVE_SMAA_H
#include <stddef.h>
/* OpenGL 3.2 context must be current on the calling thread. The input is an
 * RGB8/RGBA8 single-sample texture; output is an owned single-sample FBO. */
int gp_smaa_open(char *error,size_t error_size);
int gp_smaa_apply(unsigned source_texture,int width,int height,
                  unsigned *output_framebuffer,char *error,size_t error_size);
void gp_smaa_close(void);
/* Reload the OpenGL entry points through lookup("glName"); used when the
 * render thread starts or stops recording (docs/RENDER-THREAD.md). */
void gp_smaa_dispatch(void *(*lookup)(const char *name));
#endif
