#ifndef GP_FRONTEND_ART_H
#define GP_FRONTEND_ART_H
#include "native_render.h"
typedef struct gp_frontend_art gp_frontend_art;
/* Load validated source-sized artwork. No renderer or frame is needed. */
gp_frontend_art *gp_frontend_art_load(const char *path,char *error,size_t error_size);
/* Draw a canonical replacement for1422/1434/1454/6935/1464 directly in logical
 * 640x480. Returns1drawn,0no replacement,-1failure. Original UI draws follow. */
int gp_frontend_art_draw(gp_frontend_art *art,unsigned resource_id);
/* Release GPU objects while their owning context is still alive. CPU master
 * pixels remain, allowing another context to upload each master once. */
void gp_frontend_art_release_gpu(gp_frontend_art *art);
void gp_frontend_art_destroy(gp_frontend_art *art);
const char *gp_frontend_art_error(const gp_frontend_art *art);
/* Fallback identity only for an original640x480 BGR555 source resource,
 * before any rendering. Explicit source ID is preferred. */
unsigned gp_frontend_original_id(const uint8_t *pixels,size_t bytes);
int gp_frontend_art_dimensions(const gp_frontend_art *art,unsigned resource_id,
                                unsigned *width,unsigned *height);
/* Returns 1 for a replaced loading tile, 0 for original fallback, -1 on failure. */
int gp_frontend_art_loading_draw(gp_frontend_art *art,uint32_t handle,
    int logical_width,int logical_height,int physical_width,int physical_height);
#endif
