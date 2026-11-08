#ifndef GP_PROJECTION_H
#define GP_PROJECTION_H
#include <stdint.h>

typedef struct {
    uint64_t setup_calls, adjusted_calls, unsupported_calls;
    unsigned hor_plus, scale_percent;
    uint32_t viewport_width,viewport_height,original_focal,applied_focal;
} GPProjectionDiagnostics;

/* Native baseline camera preference. False returns the original focal exactly;
 * the legacy scale75..150 applies only with HorPlus enabled. Reject invalid
 * input before changing configuration. No viewport or display mode is changed. */
int gp_projection_configure(int hor_plus,unsigned scale_percent);
uint32_t gp_projection_focal(uint32_t original,uint32_t viewport_width,
    uint32_t viewport_height,int hor_plus,unsigned scale_percent);
/* Called only at original gameplay camera setup469F5B. Reads the actual
 * original viewport, before both the original camera/frustum and view builder. */
uint32_t gp_projection_adjust_focal(uint32_t original);
int gp_projection_configure_degrees(unsigned degrees);
uint32_t gp_projection_degrees_focal(unsigned degrees,uint32_t width,uint32_t height);
GPProjectionDiagnostics gp_projection_diagnostics(void);
#endif
