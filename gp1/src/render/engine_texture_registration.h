#ifndef GP_ENGINE_TEXTURE_REGISTRATION_H
#define GP_ENGINE_TEXTURE_REGISTRATION_H

#include <stddef.h>
#include <stdint.h>

enum { GP_ENGINE_TEXTURE_RECORD_BYTES = 72 };
typedef struct { uint8_t bytes[GP_ENGINE_TEXTURE_RECORD_BYTES]; } gp_engine_texture_record;
typedef struct {
    uint32_t owner_handle;       /* OEM EAX: address of the resource handle cell. */
    uint8_t descriptor[8];      /* Eight source TEX bytes at MEM32(EAX). */
    uint8_t mode_flags;         /* OEM byte 5796DC. */
    uint32_t force_flag;        /* OEM EDX; nonzero forces record +4 bit 0. */
} gp_engine_texture_registration_input;
typedef struct {
    uint32_t index;             /* OEM indices start at one; zero is sentinel. */
    int created;
} gp_engine_texture_registration_result;

/* Isolated untagged 4A1CB4 record stage. *count is OEM 57964C; records[0]
 * remains untouched. No texture upload, resource lifetime, or packet effects. */
int gp_engine_texture_registration_apply(
    const gp_engine_texture_registration_input *input,
    gp_engine_texture_record *records, size_t capacity, uint32_t *count,
    gp_engine_texture_registration_result *result);

#endif
