#include "win32hle.h"
#include "projection.h"
#include <assert.h>
#include <stdio.h>
ptrdiff_t g_mem_base;

int main(void) {
    assert(gp_projection_degrees_focal(90,640,480)==320);
    assert(gp_projection_degrees_focal(90,1280,720)==480);
    assert(gp_projection_degrees_focal(90,2560,1080)==720);
    assert(gp_projection_degrees_focal(70,640,480)>320);
    assert(gp_projection_degrees_focal(80,640,480)==381);
    assert(!gp_projection_degrees_focal(91,640,480));
    assert(!gp_projection_degrees_focal(69,640,480));

    assert(gp_projection_focal(460,640,480,0,125)==460);
    assert(gp_projection_focal(460,640,480,1,100)==460);
    assert(gp_projection_focal(460,640,480,1,125)==368);
    assert(gp_projection_focal(2300,3200,2000,1,100)==1917);
    assert(gp_projection_focal(2300,3200,2000,1,125)==1533);
    assert(gp_projection_focal(460,640,480,1,75)==613);
    assert(gp_projection_focal(460,640,480,1,150)==307);
    for(unsigned h=480;h<=6144;h+=48) {
        unsigned w=h*4/3;
        for(unsigned original=1;original<16384;original+=137) {
            assert(gp_projection_focal(original,w,h,1,100)==original);
            assert(gp_projection_focal(original,w,h,0,150)==original);
        }
    }
    /* All original view-depth width multipliers. The resulting vertical span
     * stays fixed across wider aspects, within unavoidable integer rounding. */
    unsigned widths[]={640,1280,1920,2560,3200,3840,8192},heights[]={480,720,1080,1440,2000,2160,4320};
    unsigned multipliers[]={230,240,245,273};
    for(unsigned m=0;m<4;++m)for(unsigned i=0;i<7;++i)for(unsigned scale=75;scale<=150;++scale) {
        unsigned original=widths[i]*multipliers[m]/320;
        uint64_t den=(uint64_t)widths[i]*3*scale,num=(uint64_t)original*heights[i]*400;
        unsigned out=gp_projection_focal(original,widths[i],heights[i],1,scale);
        int64_t error=(int64_t)((uint64_t)out*den)-(int64_t)num;
        assert(error>=-(int64_t)(den/2) && error<=(int64_t)(den/2));
        assert(out && out<=16383);
    }
    for(unsigned bad=0;bad<6;++bad) {
        unsigned w=bad==0?639:bad==1?8193:640,h=bad==2?479:bad==3?8193:bad==4?640:480;
        unsigned scale=bad==5?151:100;
        assert(gp_projection_focal(460,w,h,1,scale)==460);
    }
    assert(gp_projection_focal(0,640,480,1,100)==0);
    assert(gp_projection_focal(UINT32_MAX,8192,6144,1,75)==UINT32_MAX);
    assert(gp_projection_focal(1,8192,480,1,150)==1); /* Rounded zero rejected. */
    void *arena=calloc(1,0x600000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    MEM32(0x531938)=640;MEM32(0x53193c)=480;
    assert(gp_projection_configure(1,125));assert(gp_projection_adjust_focal(460)==368);
    assert(!gp_projection_configure(0,74));assert(gp_projection_adjust_focal(460)==368);
    GPProjectionDiagnostics d=gp_projection_diagnostics();
    assert(d.setup_calls==2 && d.adjusted_calls==2 && !d.unsupported_calls);
    assert(d.viewport_width==640 && d.viewport_height==480 && d.original_focal==460 && d.applied_focal==368);
    /* Presentation dimensions are neither passed nor consulted. */
    MEM32(0x531938)=8192;MEM32(0x53193c)=480;
    assert(gp_projection_adjust_focal(1)==1);assert(gp_projection_diagnostics().unsupported_calls==1);
    assert(gp_projection_configure(0,100));assert(gp_projection_adjust_focal(460)==460);
    assert(!gp_projection_diagnostics().hor_plus);free(arena);
    puts("Native projection math and actual-viewport adapter passed");return 0;
}
