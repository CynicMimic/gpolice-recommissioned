#ifndef GP_ENGINE_SCALED_ENTRY_H
#define GP_ENGINE_SCALED_ENTRY_H
#include <stdint.h>

/* 49D0B4 and 49DA44: EAX owner cell, EDX/EBX source X/Y, ECX source
 * width, ESP points at the return address. The generated hook consumes
 * 28 or 40 bytes total, respectively. */
int gp_native_scaled_entry(uint32_t entry,uint32_t handle,uint32_t sx,
    uint32_t sy,uint32_t source_width,uint32_t stack);
#endif
