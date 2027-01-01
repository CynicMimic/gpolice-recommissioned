#ifndef GP_NATIVE_SMAA_H
#define GP_NATIVE_SMAA_H
#include <stddef.h>
/* OpenGL 3.2 context must be current on the calling thread. *colour is the
 * single-sample RGB8 texture attached to framebuffer as colour 0, with linear
 * filtering and clamped edges, and that attachment is framebuffer's only draw
 * buffer. The smoothed picture is drawn into a second such texture, which takes
 * its place: framebuffer keeps its depth, stencil and other attachments, *colour
 * names the smoothed texture, and drawing can go on in the same framebuffer. */
int gp_smaa_open(char *error,size_t error_size);
int gp_smaa_apply(unsigned framebuffer,unsigned *colour,int width,int height,
                  char *error,size_t error_size);
void gp_smaa_close(void);
/* Reload the OpenGL entry points through lookup("glName"); used when the
 * render thread starts or stops recording (docs/RENDER-THREAD.md). */
void gp_smaa_dispatch(void *(*lookup)(const char *name));
#endif
