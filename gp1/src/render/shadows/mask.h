#ifndef GP_SHADOW_MASK_H
#define GP_SHADOW_MASK_H
#include <stdint.h>
#include <stddef.h>
#define GP_SHADOW_MASK_SIDE 65u
#define GP_SHADOW_MASK_STEP 256
typedef struct {
    int32_t x,z;
    uint8_t alpha[GP_SHADOW_MASK_SIDE*GP_SHADOW_MASK_SIDE];
    unsigned active;
} GPShadowMask;
/* World-aligned silhouette union with a separable soft edge, never a sum of
 * overlapping aircraft faces. Output is unchanged on invalid input. */
int gp_shadow_mask_build(const double (*vertices)[3],unsigned nv,
                         const uint16_t (*triangles)[3],unsigned nt,
                         const int32_t origin[3],const int16_t basis[9],
                         GPShadowMask *out);
/* Native style: same silhouette, half the Gaussian-equivalent blur sigma. */
int gp_shadow_mask_build_half_soft(const double (*vertices)[3],unsigned nv,
    const uint16_t (*triangles)[3],unsigned nt,const int32_t origin[3],
    const int16_t basis[9],GPShadowMask *out);
#endif
