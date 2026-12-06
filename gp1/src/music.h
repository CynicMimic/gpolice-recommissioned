#ifndef GP_MUSIC_H
#define GP_MUSIC_H
#include <stdint.h>

/* Native scope for the OEM TOC reader. It temporarily selects absolute MSF,
 * but its callers cache playback positions in TMSF. No guest registers or
 * instruction bytes are modified by these helpers. Called under the same
 * guest-machine lock as the MCI adapter. */
typedef struct {
    uint64_t device_generation;
    uint32_t time_format;
} gp_music_toc_scope;

gp_music_toc_scope gp_music_toc_begin(void);
void gp_music_toc_end(gp_music_toc_scope scope);

#endif
