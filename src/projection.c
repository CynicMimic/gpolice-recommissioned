/* Native focal-input contract, adapted from display.c gp_adjust_focal.
 * Configuration controls the original camera input; projection and culling
 * subsequently use that same camera. Presentation/window pixels are not used. */
#include "win32hle.h"
#include "projection.h"
#include <math.h>

static int hor_plus;
static unsigned fov_degrees;
static unsigned scale_percent=100;
static GPProjectionDiagnostics diagnostics;

int gp_projection_configure(int enabled,unsigned scale) {
    if(scale<75 || scale>150)return 0;
    hor_plus=!!enabled;scale_percent=scale;fov_degrees=0;return 1;
}
static int supported(uint32_t original,uint32_t width,uint32_t height,unsigned scale) {
    return original && width>=640 && width<=8192 && height>=480 && height<=8192 &&
        width*3>=height*4 && scale>=75 && scale<=150;
}
static uint64_t scaled(uint32_t original,uint32_t width,uint32_t height,unsigned scale) {
    uint64_t numerator=(uint64_t)original*height*4*100;
    uint64_t denominator=(uint64_t)width*3*scale;
    return (numerator+denominator/2)/denominator;
}
uint32_t gp_projection_focal(uint32_t original,uint32_t width,uint32_t height,int enabled,unsigned scale) {
    if(!enabled || !supported(original,width,height,scale))return original;
    uint64_t result=scaled(original,width,height,scale);
    return result && result<=16383?(uint32_t)result:original;
}
uint32_t gp_projection_adjust_focal(uint32_t original) {
    uint32_t width=MEM32(0x531938),height=MEM32(0x53193c);
    uint32_t result=fov_degrees?gp_projection_degrees_focal(fov_degrees,width,height):gp_projection_focal(original,width,height,hor_plus,scale_percent);
    if(!result)result=original;
    ++diagnostics.setup_calls;if(result!=original)++diagnostics.adjusted_calls;
    if(hor_plus) {
        int valid=supported(original,width,height,scale_percent);
        uint64_t selected=valid?scaled(original,width,height,scale_percent):0;
        if(!valid || !selected || selected>16383)++diagnostics.unsupported_calls;
    }
    diagnostics.viewport_width=width;diagnostics.viewport_height=height;
    diagnostics.original_focal=original;diagnostics.applied_focal=result;return result;
}
GPProjectionDiagnostics gp_projection_diagnostics(void) {
    GPProjectionDiagnostics out=diagnostics;out.hor_plus=hor_plus;out.scale_percent=scale_percent;return out;
}

uint32_t gp_projection_degrees_focal(unsigned degrees,uint32_t width,uint32_t height){
    if(degrees<70||degrees>90||width<640||height<480||width>8192||height>8192)return 0;
    double reference=width*3>=height*4?height*4./3.:width;
    return (uint32_t)lround(reference/(2.*tan(degrees*3.14159265358979323846/360.)));
}
int gp_projection_configure_degrees(unsigned degrees){
    if(degrees<70||degrees>90)return 0;
    fov_degrees=degrees;hor_plus=1;return 1;
}
