#ifndef GP_ENGINE_REGISTRATION_OWNER_H
#define GP_ENGINE_REGISTRATION_OWNER_H

#include "engine_texture.h"
#include "engine_texture_slot.h"

/* The OEM's 72-byte records fill exactly 0x5429E0..0x5669DF; its 4-byte
 * map then fills 0x5669E0..0x5689DF. Both hold 2048 entries, with index 0
 * reserved, so index 2048 would overwrite the adjacent region. */
enum { GP_ENGINE_REGISTRATION_CAPACITY = 2048 };
typedef enum { GP_REGISTRATION_MIRROR_COMMIT=1, GP_REGISTRATION_MIRROR_RESET=2 }
    gp_engine_registration_mirror_kind;
typedef struct {
    gp_engine_registration_mirror_kind kind;
    uint32_t last_index;          /* OEM 57964C after commit; zero on reset. */
    uint32_t previous_last_index; /* For clearing stale guest state on reset. */
    uint32_t registration_index;
    uint32_t registration_address;/* OEM 5429E0 + 72*registration_index. */
    uint32_t descriptor_address;  /* Native mirror: TEX descriptor +4 gets index. */
    uint32_t map_address;         /* OEM 5669E0 + 4*registration_index. */
    uint32_t slot_index;          /* Native-owned slot, here same as record index. */
    gp_engine_texture_record record;
    gp_engine_texture_slot slot;
} gp_engine_registration_mirror_event;
/* Callback must publish all event fields or fail closed. A failed callback
 * leaves the owner uncommitted; caller must abort the live session because
 * guest-memory writes could have been partial. */
typedef int (*gp_engine_registration_mirror)(void *context,
    const gp_engine_registration_mirror_event *event);

typedef struct gp_engine_registration_owner gp_engine_registration_owner;
gp_engine_registration_owner *gp_engine_registration_owner_create(
    gp_engine_textures *cache,const gp_engine_resources *resources,
    gp_engine_registration_mirror mirror,void *mirror_context);
void gp_engine_registration_owner_destroy(gp_engine_registration_owner *owner);
int gp_engine_registration_owner_register(gp_engine_registration_owner *owner,
    uint32_t owner_handle_cell,uint32_t force_flag,uint8_t mode_flags,
    char *error,size_t error_size);
int gp_engine_registration_owner_resolve(const gp_engine_registration_owner *owner,
    uint32_t registration_index,uint32_t expected_owner_handle_cell,
    gp_engine_texture_slot_link *out);
/* Native image token by stable owner handle, even if a later OEM registration
 * reuses its former table index. Index/slot are zero in this native link. */
int gp_engine_registration_owner_resolve_image(const gp_engine_registration_owner *owner,
    uint32_t owner_handle_cell,gp_engine_texture_slot_link *out);
/* Resolve a logical state-1 token back to its owning handle cell. A reset
 * retains OEM slot identity until a later registration overwrites that index. */
int gp_engine_registration_owner_lookup_token(
    const gp_engine_registration_owner *owner,uint32_t device_token,
    gp_engine_texture_slot_link *out);
int gp_engine_registration_owner_reset(gp_engine_registration_owner *owner);
uint32_t gp_engine_registration_owner_last_index(const gp_engine_registration_owner *owner);
/* Highest retained slot since the most recent native image-set replacement.
 * OEM mode reset clears the active count but leaves later slot metadata. */
uint32_t gp_engine_registration_owner_high_water(const gp_engine_registration_owner *owner);

#endif
