#ifndef GP_OEM_RESOURCES_H
#define GP_OEM_RESOURCES_H
#include "engine_texture.h"
#include "engine_geometry.h"

/* Calls are native compiled OEM resource code, never graphics API calls.
 * The binding preserves the caller's register/flags/x87 context. */
typedef struct {
    void *context;
    int (*read)(void *context,uint32_t address,void *out,size_t size);
    int (*write)(void *context,uint32_t address,const void *data,size_t size);
    uint32_t (*call)(void *context,uint32_t entry,uint32_t argument_eax);
} gp_oem_memory;
typedef struct gp_oem_resources gp_oem_resources;
gp_oem_resources *gp_oem_resources_create(const gp_oem_memory *memory);
/* Fails if leases are still live; never silently loses engine pins. */
int gp_oem_resources_destroy(gp_oem_resources *owner);
gp_engine_resources gp_oem_resource_callbacks(gp_oem_resources *owner);
const char *gp_oem_resource_error(const gp_oem_resources *owner);
/* Publish the native registration index into a pinned TEX descriptor's
 * OEM runtime field +4, and update its cached snapshot without treating
 * that bookkeeping write as a new image-content revision. */
int gp_oem_resources_mirror_tex_index(gp_oem_resources *owner,
    uint32_t handle_cell,uint32_t descriptor_address,uint16_t index);
/* Snapshot scene coordinates from their real OEM globals. Clipping domain
 * must be supplied by the owning native scene; it is not guessed here. */
int gp_oem_scene_read(const gp_oem_memory *memory,float near_depth,float far_depth,
                      gp_engine_view *out,char *error,size_t error_size);
/* Real runtime binding to checked host reservations and native OEM dispatch. */
gp_oem_memory gp_oem_runtime_memory(void);
void gp_oem_runtime_guest_call_hook(void (*hook)(void));
const uint8_t *gp_oem_runtime_guest(void);
#endif
