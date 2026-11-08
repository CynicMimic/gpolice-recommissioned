#ifndef GP_ENGINE_TEXTURE_SLOT_H
#define GP_ENGINE_TEXTURE_SLOT_H

#include "engine_texture_registration.h"

enum { GP_ENGINE_TEXTURE_SLOT_BYTES = 24 };
typedef struct { uint8_t bytes[GP_ENGINE_TEXTURE_SLOT_BYTES]; } gp_engine_texture_slot;
typedef struct {
    uint32_t owner_handle;       /* Registration +0: stable owner-cell address. */
    uint32_t registration_index; /* Index into 72-byte record table. */
    uint32_t slot_index;         /* Registration +0x44: index into 24-byte slot table. */
    uint32_t device_token;       /* Slot +8: logical D3D state-1 value. */
} gp_engine_texture_slot_link;

/* Pure reached-draw link decode. `upload_committed` must be established by
 * the caller from an actual upload owner, never inferred from +0x44 alone:
 * a newly registered record has +0x44=0, and slot zero may be valid. */
int gp_engine_texture_slot_resolve(const gp_engine_texture_record *records,
    size_t record_capacity, uint32_t last_registration_index,
    uint32_t registration_index, uint32_t expected_owner_handle,
    const gp_engine_texture_slot *slots, size_t slot_capacity,
    int upload_committed, gp_engine_texture_slot_link *out);

#endif
