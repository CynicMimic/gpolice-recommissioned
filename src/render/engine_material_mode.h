#ifndef GP_ENGINE_MATERIAL_MODE_H
#define GP_ENGINE_MATERIAL_MODE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t capability_d9; /* OEM 5797D9; bits 0x10/0x20. */
    uint8_t capability_cc; /* OEM 5797CC; bit 0x02. */
    uint8_t capability_d0; /* OEM 5797D0; bit 0x02. */
    uint8_t capability_e4; /* OEM 5797E4; bit 0x08. */
    uint32_t renderer_result_57969c; /* Result of OEM 4A7184. */
    int inputs_verified; /* All preceding COM/config writes were observed. */
} gp_engine_material_mode_input;

typedef struct {
    uint32_t primary_src, primary_dst;     /* OEM 5429B8/BC. */
    uint32_t secondary_src, secondary_dst; /* OEM 5429C0/C4. */
    uint32_t alpha_state_id; /* OEM 5429C8. */
    uint32_t state21;        /* OEM 5429CC. */
    uint32_t stipple_setting; /* OEM 5795B8. */
} gp_engine_material_mode_result;

/* Source slice 4941AF..49424D, including fallback labels 494834/494856.
 * This does not derive capability bytes or the renderer result from COM. */
int gp_engine_material_mode_select(const gp_engine_material_mode_input *in,
                                   gp_engine_material_mode_result *out,
                                   char *error, size_t error_size);

#endif
