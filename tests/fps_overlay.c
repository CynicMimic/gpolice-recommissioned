#include "fps_overlay.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static gp_render_info capture;
static unsigned calls,vertices;
static int fail_draw;
int gp_render_lines(gp_render_class kind,const gp_render_vertex *v,size_t count) {
    assert(kind==GP_RENDER_UI && count && count%2==0 && count<=1024);
    gp_fps_layout box;assert(gp_fps_overlay_layout(&capture,0,&box));
    for(size_t i=0;i<count;i++) {
        double x=(double)v[i].x*capture.width/capture.logical_width+capture.x;
        double y=(double)v[i].y*capture.height/capture.logical_height+capture.y;
        assert(isfinite(x) && isfinite(y));
        /* Preserve the prior stroke-weight formula, including ink extending
         * slightly beyond nominal cells at tiny scales/heavy strokes. */
        assert(x>=box.x-(int)box.scale-.001 && x<=box.x+box.width+(int)box.scale+.001);
        assert(y>=box.y-(int)box.scale-.001 && y<=box.y+box.height+(int)box.scale+.001);
        assert(x>=capture.x-.001 && x<=capture.x+capture.width+.001);
        assert(y>=capture.y-.001 && y<=capture.y+capture.height+.001);
        assert(v[i].depth==1 && v[i].reciprocal_w==1);
        for(unsigned c=0;c<4;c++)assert(v[i].rgba[c]==255);
    }
    ++calls;vertices+=(unsigned)count;return !fail_draw;
}
static void sample(gp_render_info *info,uint64_t frames,uint64_t milliseconds,int gameplay) {
    info->presented_frames=frames;info->last_present_ns=milliseconds*1000000;
    gp_fps_overlay_presented(info,gameplay);
}
int main(void) {
    gp_render_info info={.drawable_width=640,.drawable_height=480,.width=640,.height=480,.logical_width=640,.logical_height=480};
    assert(gp_fps_overlay_configure(1,150,1));
    sample(&info,1,0,1);assert(!gp_fps_overlay_diagnostics().ready);
    sample(&info,30,499,1);assert(!gp_fps_overlay_diagnostics().ready);
    sample(&info,31,500,1);gp_fps_diagnostics d=gp_fps_overlay_diagnostics();
    assert(d.ready && d.fps_tenths==600 && !strcmp(d.label,"FPS 60.0"));
    uint64_t updates=d.updates;
    /* Failed, duplicate and merely submitted frames must not count. */
    for(unsigned i=0;i<100;i++){info.submitted_frames++;gp_fps_overlay_presented(&info,1);}
    assert(gp_fps_overlay_diagnostics().updates==updates);
    sample(&info,61,1000,1);assert(gp_fps_overlay_diagnostics().fps_tenths==600);
    sample(&info,151,2500,1);assert(gp_fps_overlay_diagnostics().fps_tenths==600); /* exactly1500ms retains sample */
    sample(&info,152,4001,1);assert(!gp_fps_overlay_diagnostics().ready && !strcmp(gp_fps_overlay_diagnostics().label,"FPS --"));
    sample(&info,182,4501,1);assert(gp_fps_overlay_diagnostics().fps_tenths==600);
    capture=info;assert(gp_fps_overlay_draw(&info,1,0,0));assert(!calls);
    sample(&info,212,5001,1);assert(gp_fps_overlay_diagnostics().fps_tenths==600);
    assert(gp_fps_overlay_draw(&info,1,1,0));assert(calls&&vertices);
    gp_fps_layout layout;assert(gp_fps_overlay_layout(&info,0,&layout));
    assert(layout.scale==4&&layout.x==440&&layout.y==8&&layout.width==192&&layout.height==24);
    /* Exact rounding to tenths:31 new successful frames over501ms. */
    sample(&info,243,5502,1);assert(gp_fps_overlay_diagnostics().fps_tenths==619);
    sample(&info,243,5502,0);assert(!gp_fps_overlay_diagnostics().tracking);
    unsigned prior_calls=calls;assert(gp_fps_overlay_draw(&info,0,1,0));assert(calls==prior_calls);
    sample(&info,244,6002,1);assert(!gp_fps_overlay_diagnostics().ready);
    sample(&info,274,6502,1);assert(gp_fps_overlay_diagnostics().fps_tenths==600);
    /* Renderer/context counter reset and clock rollback both discard history. */
    sample(&info,1,7000,1);assert(!gp_fps_overlay_diagnostics().ready);
    sample(&info,31,7500,1);assert(gp_fps_overlay_diagnostics().ready);
    sample(&info,32,7400,1);assert(!gp_fps_overlay_diagnostics().ready);
    sample(&info,32,7400,1);assert(!gp_fps_overlay_diagnostics().ready);
    sample(&info,62,7900,1);assert(gp_fps_overlay_diagnostics().fps_tenths==600);
    /* A pathological count must never overflow arithmetic or the label. */
    sample(&info,UINT64_MAX,8400,1);d=gp_fps_overlay_diagnostics();
    assert(d.fps_tenths==UINT64_MAX && strlen(d.label)<sizeof d.label);
    d=gp_fps_overlay_diagnostics();assert(!gp_fps_overlay_configure(0,49,1));
    gp_fps_diagnostics after=gp_fps_overlay_diagnostics();assert(!memcmp(&d,&after,sizeof d));
    assert(!gp_fps_overlay_configure(0,301,1));assert(gp_fps_overlay_diagnostics().enabled);
    assert(gp_fps_overlay_configure(0,150,1));prior_calls=calls;
    sample(&info,1,9000,1);assert(gp_fps_overlay_draw(&info,1,1,0));assert(calls==prior_calls);
    assert(gp_fps_overlay_configure(1,150,1));sample(&info,1,10000,1);sample(&info,31,10500,1);
    /* Actual glyph cells stay 24 pixels high across all drawable sizes and
     * logical render scales, including HiDPI and offset letterboxed viewports. */
    const int sizes[][2]={{640,480},{960,720},{1280,720},{1600,1000},{1920,1080},{3200,2000},{3840,2160},{5120,1440}};
    for(unsigned i=0;i<sizeof sizes/sizeof sizes[0];i++)for(int logical=0;logical<2;logical++){
        info=(gp_render_info){.drawable_width=sizes[i][0]+40,.drawable_height=sizes[i][1]+20,.x=20,.y=10,
          .width=sizes[i][0],.height=sizes[i][1],.logical_width=logical?640:sizes[i][0],.logical_height=logical?480:sizes[i][1]};
        capture=info;assert(gp_fps_overlay_draw(&info,1,1,0));assert(gp_fps_overlay_layout(&info,0,&layout));
        assert(layout.height==24&&layout.width==192&&layout.y==18&&layout.x==20+sizes[i][0]-200&&!layout.bitmap);
    }
    gp_fps_layout sentinel=layout;info.logical_width=0;
    assert(!gp_fps_overlay_layout(&info,0,&layout)&&!memcmp(&layout,&sentinel,sizeof layout));
    info.logical_width=640;info.x=9999;assert(!gp_fps_overlay_layout(&info,0,&layout));info.x=20;
    assert(!gp_fps_overlay_layout(&info,33,&layout));capture=info;
    fail_draw=1;uint64_t drawn=gp_fps_overlay_diagnostics().drawn_frames;
    assert(!gp_fps_overlay_draw(&info,1,1,0)&&gp_fps_overlay_diagnostics().drawn_frames==drawn);
    fail_draw=0;gp_fps_overlay_presented(NULL,1);assert(!gp_fps_overlay_diagnostics().tracking);
    puts("FPS timing, resets, gameplay-only visibility, failure ownership and fixed physical size across 8 resolutions passed");return 0;
}
