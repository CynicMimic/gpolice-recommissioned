#ifndef GP_FPS_OVERLAY_FIXTURE_H
#define GP_FPS_OVERLAY_FIXTURE_H
#include "bitmap_text.h"
#include <string.h>

/* Synthetic engine state. Atlas coordinates form an8x7 grid; this does not
 * contain proprietary bitmap pixels or claim their appearance. */
static struct {
    unsigned width,height,scale,viewport_width,viewport_height;
    int origin_x,origin_y,active,logical_width,logical_height;
    uint32_t missing_address;
} fixture={640,480,2,640,480,0,0,1,640,480,0};
static int fixture_read(void *context,uint32_t address,void *out,size_t size) {
    (void)context;if(size!=4 || address==fixture.missing_address)return 0;
    uint32_t value;
    switch(address) {
        case 0x531938:value=fixture.width;break;
        case 0x53193c:value=fixture.height;break;
        case 0x509c74:value=fixture.scale;break;
        case 0x53e0b8:value=0x600000;break;
        case 0x60000c:value=0x600100;break;
        case 0x600108:value=(uint32_t)fixture.origin_x;break;
        case 0x60010c:value=(uint32_t)fixture.origin_y;break;
        case 0x600118:value=fixture.viewport_width;break;
        case 0x60011c:value=fixture.viewport_height;break;
        default:
            if(address<0x509ab0 || address>=0x509ab0+49*8 || address%4)return 0;
            unsigned index=(address-0x509ab0)/8;
            value=(address-0x509ab0)%8?(index/8)*6:(index%8)*6;break;
    }
    uint8_t *b=out;for(unsigned i=0;i<4;i++)b[i]=(uint8_t)(value>>(i*8));return 1;
}
int gp_native_engine_view(gp_engine_view *out) {
    if(!fixture.active || !out)return 0;
    *out=(gp_engine_view){.read=fixture_read,.width=fixture.logical_width,.height=fixture.logical_height};return 1;
}
static void fixture_engine(unsigned width,unsigned height,unsigned scale,const gp_render_info *info) {
    fixture.width=fixture.viewport_width=width;fixture.height=fixture.viewport_height=height;fixture.scale=scale;
    fixture.logical_width=info->logical_width;fixture.logical_height=info->logical_height;
    fixture.origin_x=fixture.origin_y=0;fixture.missing_address=0;fixture.active=1;
}
#endif
