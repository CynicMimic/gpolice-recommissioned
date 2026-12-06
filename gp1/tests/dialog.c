/* Ordinary resource-style controls must paint and retain real input semantics.
 * No game bytes/assets are required for this regression test. */
#include "host.h"
#include "win32hle.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

const recomp_dispatch_entry_t recomp_dispatch_table[] = {{0, NULL}};
const uint32_t recomp_dispatch_count = 0;
static uint32_t clicks;
static void watch(uint32_t h, uint32_t m, uint32_t w, uint32_t l) {
    (void)h; (void)l;
    if (m==0x111 && (w&0xffff)==102) clicks++;
}
static uint32_t api(const char *name,int n,uint32_t *a) { return hle_call_guest(hle_resolve(name),n,a); }
static uint32_t window(const char *cls,const char *title,uint32_t style,int x,int y,int w,int h,uint32_t parent,uint32_t id) {
    uint32_t mark=hle_scratch_mark();
    uint32_t a[]={0,hle_scratch_copy(cls,strlen(cls)+1),hle_scratch_copy(title,strlen(title)+1),style,x,y,w,h,parent,id,0,0};
    uint32_t out=api("CreateWindowExA",12,a);
    hle_scratch_release(mark);return out;
}
static void drain(void) {
    uint32_t msg=hle_va(hle_alloc(28));
    for(int n=0;n<200;n++) {
        if(!api("PeekMessageA",5,(uint32_t[]){msg,0,0,0,1})) return;
        api("DispatchMessageA",1,(uint32_t[]){msg});
    }
    assert(!"Paint/input queue did not become idle");
}
static unsigned long long digest(const uint8_t *p,int pitch,int x,int y,int w,int h) {
    unsigned long long out=1469598103934665603ULL;
    for(int row=y;row<y+h;row++) for(int i=x*4;i<(x+w)*4;i++) out=(out^p[row*pitch+i])*1099511628211ULL;
    return out;
}
int main(void) {
    recomp_host_init();
    hle_proc_hook=watch;
    uint32_t dlg=window("#32770","Control paint test",0x10c00000,50,50,360,220,0,0);
    uint32_t button=window("Button","&Play",0x50010001,20,25,100,25,dlg,101);
    uint32_t check=window("Button","&Sound",0x50010003,20,65,120,20,dlg,102);
    uint32_t label=window("Static","Original label",0x50000000,20,100,160,20,dlg,103);
    assert(dlg && button && check && label);
    drain();
    const uint8_t *px=NULL; int w=0,h=0,pitch=0,bpp=0;unsigned seq=0;
    assert(hle_gdi_window_frame(&px,&w,&h,&pitch,&bpp,&seq));
    assert(px && w==640 && h==480 && bpp==32);
    /* Both the face and caption must be visible, with untouched area outside. */
    assert(*(const uint32_t *)(px+210*pitch+400*4)==0xc0c0c0);
    assert(*(const uint32_t *)(px+10*pitch+10*4)==0);
    int dark=0,light=0;
    for(int y=150;y<170;y++) for(int x=70;x<230;x++) {
        uint32_t c=*(const uint32_t *)(px+y*pitch+x*4)&0xffffff;
        dark+=c<0x505050; light+=c==0xc0c0c0;
    }
    assert(dark>20 && light>100);
    unsigned long long before=digest(px,pitch,70,115,120,20);
    hle_input_mouse(0x201,76,123); drain();
    hle_input_mouse(0x202,76,123); drain();
    assert(clicks==1 && hle_send(check,0xf0,0,0)==1);
    assert(before!=digest(px,pitch,70,115,120,20));
    /* Disabled controls retain their appearance but cannot receive clicks. */
    api("EnableWindow",2,(uint32_t[]){check,0});drain();
    hle_input_mouse(0x201,76,123);drain();hle_input_mouse(0x202,76,123);drain();
    assert(clicks==1 && hle_send(check,0xf0,0,0)==1);
    /* Changing a static label schedules and visibly changes its painting. */
    before=digest(px,pitch,70,150,160,20);
    uint32_t txt=hle_va(hle_alloc(16));strcpy(hle_ptr(txt),"Changed label");
    hle_send(label,0xc,0,txt);drain();
    assert(before!=digest(px,pitch,70,150,160,20));
    /* A bitmap in a child window uses the child's origin, as text/fills do.
     * Exercise both source and destination viewport/window offsets. */
    uint32_t source[16]; for(int i=0;i<16;i++) source[i]=0x123400u+i;
    uint32_t from=hle_gdi_surface_dc((uint8_t *)source,4,4,16,32);
    uint32_t to=hle_gdi_window_dc();
    api("SetViewportOrgEx",4,(uint32_t[]){to,310,210,0});
    api("SetWindowOrgEx",4,(uint32_t[]){to,10,10,0});
    api("SetViewportOrgEx",4,(uint32_t[]){from,2,2,0});
    api("SetWindowOrgEx",4,(uint32_t[]){from,1,1,0});
    api("BitBlt",9,(uint32_t[]){to,0,0,2,2,from,0,0,0x00cc0020});
    assert(*(const uint32_t *)(px+200*pitch+300*4)==source[5]);
    assert(*(const uint32_t *)(px+201*pitch+301*4)==source[10]);
    assert(*(const uint32_t *)(px+0*pitch+0*4)==0);
    hle_gdi_release_dc(from);hle_gdi_release_dc(to);
    puts("Dialog regression: paint, checkbox input, disabled clicks, label repaint and bitmap DC origins passed");
    return 0;
}
