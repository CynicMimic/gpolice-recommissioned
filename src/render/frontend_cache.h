#ifndef GP_FRONTEND_CACHE_H
#define GP_FRONTEND_CACHE_H
#include <stddef.h>
/* Retains native draw descriptions only, never pixels or legacy API packets.
 * The clear and draw callbacks execute on the renderer's owning thread. */
typedef struct gp_frontend_cache gp_frontend_cache;
typedef int (*gp_frontend_cache_draw)(void *,const void *,size_t);
typedef int (*gp_frontend_cache_clear)(void *);
gp_frontend_cache *gp_frontend_cache_create(void);
void gp_frontend_cache_destroy(gp_frontend_cache *);
int gp_frontend_cache_begin(gp_frontend_cache *,const void *key,size_t key_bytes,
                            gp_frontend_cache_clear,gp_frontend_cache_draw,void *);
int gp_frontend_cache_submit(gp_frontend_cache *,const void *command,size_t bytes);
/* An identical command stream reuses the retained native render target.
 * A shorter stream must redraw, even when its entire prefix matched. */
int gp_frontend_cache_end(gp_frontend_cache *,int *reused);
/* Flush pending commands before modifying a texture used by this frame.
 * Disable caching for its remainder; the next frame establishes a new cache. */
int gp_frontend_cache_invalidate(gp_frontend_cache *);
#endif
