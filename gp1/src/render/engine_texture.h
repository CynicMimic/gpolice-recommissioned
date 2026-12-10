#ifndef GP_ENGINE_TEXTURE_H
#define GP_ENGINE_TEXTURE_H
#include "native_render.h"

/* Configure before registering textures; absent/invalid packs retain original art. */
int gp_menu_fonts_configure(const char *path);
int gp_hud_art_configure(const char *path);
int gp_hud_art_enabled(void);
void gp_hud_art_set_intensity(unsigned percent);

/* Source resources, leased from the engine resource owner. No host surface,
 * COM object, D3D texture, atlas or conversion buffer enters this interface.
 * A revision must change on replacement, including address reuse. acquire
 * pins the bytes until the matching release, even when registration fails. */
typedef struct {
    const uint8_t *data;
    size_t size;
    uint32_t address;
    uint64_t revision;
} gp_engine_blob;
typedef struct {
    void *context;
    int (*acquire)(void *context,uint32_t handle,gp_engine_blob *out);
    void (*release)(void *context,uint32_t handle);
    /* Read-only resident ownership probe: 1=current, 0=proven replaced,
     * -1=indeterminate. A replaced CPU address need not retire its GPU image. */
    int (*address_current)(void *context,uint32_t handle,uint32_t address);
} gp_engine_resources;
typedef struct {
    unsigned width,height,flags,palette_count;
    uint32_t palette_handle,bitmap_handle;
} gp_engine_texture_description;
typedef struct {
    unsigned width,height,flags;
    size_t bytes;
    uint8_t *rgba;
} gp_engine_image;
int gp_engine_texture_describe(const uint8_t *data,size_t size,
                              gp_engine_texture_description *out,
                              char *error,size_t error_size);
int gp_engine_texture_decode(const gp_engine_texture_description *description,
                            const gp_engine_blob *palette,const gp_engine_blob *bitmap,
                            gp_engine_image *out,char *error,size_t error_size);
void gp_engine_image_free(gp_engine_image *image);

/* Explicit, bounded texture owner. The callbacks are fixed while resources
 * are registered; destroying a cache releases its native GPU objects. */
typedef struct gp_engine_textures gp_engine_textures;
/* Process-wide resource generation (Rewrite 1, 9 December 2026). Every call
 * that can change a texture cache, a registration owner or the native session
 * that owns them bumps it first, so a draw-time memo of a texture's identity
 * stays exact while the generation is unchanged. */
uint64_t gp_engine_resource_generation(void);
void gp_engine_resource_changed(void);
typedef struct {
    uint32_t texture;
    unsigned width,height,flags;
    uint64_t revision;
} gp_engine_texture;
gp_engine_textures *gp_engine_textures_create(const gp_engine_resources *resources);
void gp_engine_textures_destroy(gp_engine_textures *textures);
int gp_engine_texture_register(gp_engine_textures *textures,uint32_t resource_handle,
                               int force_nearest,char *error,size_t error_size);
/* OEM 4A1CB4 records the descriptor without decoding its BMP. Staging
 * returns whether the source identity changed; the first draw uploads it. */
int gp_engine_texture_stage(gp_engine_textures *textures,uint32_t resource_handle,
                            int force_nearest,int *changed,char *error,size_t error_size);
int gp_engine_texture_metadata(const gp_engine_textures *textures,uint32_t resource_handle,
                               gp_engine_texture *out);
int gp_engine_texture_ensure(gp_engine_textures *textures,uint32_t resource_handle,
                             char *error,size_t error_size);
/* Refresh published images without entering the OEM resource loader. */
int gp_engine_textures_refresh(gp_engine_textures *textures,char *error,size_t error_size);
int gp_engine_textures_suspend(gp_engine_textures *textures);
int gp_engine_textures_prepare(gp_engine_textures *textures,char *error,size_t error_size);
int gp_engine_texture_remove(gp_engine_textures *textures,uint32_t resource_handle);
int gp_engine_texture_find(const gp_engine_textures *textures,uint32_t descriptor_address,
                          gp_engine_texture *out);
int gp_engine_texture_find_handle(const gp_engine_textures *textures,uint32_t resource_handle,
                                 gp_engine_texture *out);
/* Attach only during a fully owned native backend session. The cache outlives
 * this binding; the caller unbinds before destroying it. */
int gp_native_engine_textures(gp_engine_textures *textures);
int gp_native_engine_register_texture(uint32_t handle,uint32_t original_flags);
#endif
