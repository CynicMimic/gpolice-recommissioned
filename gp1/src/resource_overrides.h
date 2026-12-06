#ifndef GP_RESOURCE_OVERRIDES_H
#define GP_RESOURCE_OVERRIDES_H
#include <stddef.h>
#include <stdint.h>
/* Optional C036 GPBMP001 pack. Failure atomically disables all replacements. */
int gp_resource_overrides_configure(int enabled,const char *path);
int gp_resource_overrides_load(const void *pack,size_t size);
int gp_resource_overrides_active(void);
/* Original loader header: encoded location, byte size, ... relocation count. */
int gp_resource_overrides_apply(const uint32_t header[5],void *payload,size_t size);
void gp_resource_overrides_loaded(uint32_t header_address,uint32_t payload_address);
#endif
