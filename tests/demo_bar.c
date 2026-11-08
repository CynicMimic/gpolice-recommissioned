#include "demo_bar.h"
#include "demo_tools.h"
#include "render/native_render.h"
#include <assert.h>
#include "../src/bindings.h"
const char *gp_binding_hint(enum gp_action a){(void)a;return "";}
#include <math.h>
#include <stdio.h>
#include <string.h>

static int mode,paused,pause_calls,seek_calls,draw_calls,draw_ok=1;
static uint64_t duration=120000,at;
static uint8_t keys[256];
static struct gp_input_sample sample={.valid=1,.generation=7};
static int focused=1;
int gp_demo_tools_mode(void){return mode;}
uint64_t gp_demo_tools_duration_ms64(void){return duration;}
uint64_t gp_demo_tools_position_ms64(void){return at;}
int gp_demo_tools_paused(void){return paused;}
void gp_demo_tools_set_paused(int value){paused=!!value;++pause_calls;}
void gp_demo_tools_seek_ms64(uint64_t value){assert(value<=duration);at=value;++seek_calls;}
int gp_render_draw(gp_render_class cls,uint32_t texture,const gp_render_vertex *v,size_t n,const uint32_t *ix,size_t count){
    assert(cls==GP_RENDER_UI&&!texture&&n>=3&&count>=3);
    for(size_t i=0;i<n;i++)assert(isfinite(v[i].x)&&isfinite(v[i].y)&&v[i].x>=0&&v[i].y>=0);
    for(size_t i=0;i<count;i++)assert(ix[i]<n);
    ++draw_calls;return draw_ok;
}
static int input(void){return gp_demo_bar_input(keys,&sample,focused,sample.generation);}
static int next(int x,int y,unsigned buttons,int wheel){
    ++sample.serial;sample.x=x;sample.y=y;sample.buttons=buttons;sample.wheel=wheel;return input();
}
static void key(unsigned scan){keys[scan]=0x80;next(0,0,0,0);keys[scan]=0;next(0,0,0,0);}
static void fresh(void){
    mode=2;paused=0;duration=120000;at=0;memset(keys,0,sizeof keys);
    sample=(struct gp_input_sample){.valid=1,.generation=7};focused=1;
    gp_demo_bar_configure(1);input();
}
int main(void){
    gp_demo_bar_configure(1);keys[0x25]=0x80;
    assert(!input()&&!pause_calls);assert(gp_demo_bar_draw(640,480)&&!draw_calls);
    mode=2;assert(!input()&&!pause_calls); /* Held K on playback entry is ignored. */
    keys[0x25]=0;next(0,0,0,0);keys[0x25]=0x80;next(0,0,0,0);
    assert(paused&&pause_calls==1);input();next(0,0,0,0);assert(pause_calls==1);
    keys[0x25]=0;next(0,0,0,0);key(0x25);assert(!paused&&pause_calls==2);
    key(0x39);assert(!paused&&pause_calls==2); /* Space remains camera rise. */

    at=2000;key(0xcb);assert(!at);at=duration-1000;key(0xcd);assert(at==duration);
    key(0xc7);assert(!at);key(0xcf);assert(at==duration);
    duration=UINT64_MAX;at=duration-100;key(0xcd);assert(at==duration);
    key(0xc7);assert(!at);key(0xcf);assert(at==UINT64_MAX);
    assert(gp_demo_bar_draw(3200,2000)&&draw_calls); /* No narrow time counters. */
    key(0x23);assert(!gp_demo_bar_visible());int draws=draw_calls;
    assert(gp_demo_bar_draw(640,480)&&draw_calls==draws);
    key(0x25);assert(paused); /* Hidden overlay still has keyboard transport. */
    keys[0x38]=0x80;assert(!next(100,0,1,1));assert(at==UINT64_MAX);
    keys[0x38]=0;key(0x23);assert(gp_demo_bar_visible());

    fresh();keys[0x25]=0x80;focused=0;input();focused=1;input();assert(!paused);
    keys[0x25]=0;next(0,0,0,0);key(0x25);assert(paused);
    keys[0x25]=0x80;++sample.generation;input();assert(paused); /* Reacquire has no edge. */
    keys[0x25]=0;next(0,0,0,0);key(0x25);assert(!paused);

    fresh();keys[0x38]=0x80;assert(next(500,0,1,0)&&!paused); /* Held click is gated. */
    next(0,0,0,0);next(0,0,1,0);assert(paused); /* Initial pointer is on play/pause. */
    next(0,0,0,0);next(0,0,1,0);assert(!paused);next(0,0,0,0);
    next(474,6,0,0);input(); /* Duplicate single-poll sample cannot move twice. */
    next(0,0,1,0);assert(paused&&at==duration/2);
    next(1000,0,1,0);assert(at==duration&&paused);
    next(0,0,0,0);assert(!paused); /* Drag restores playback's prior running state. */
    next(-1000,0,0,0);next(0,0,1,0);assert(paused&&!at);
    key(0x23);assert(!gp_demo_bar_visible()&&!paused); /* H safely cancels a drag. */
    assert(!next(0,0,0,1)&&!at); /* Hidden mouse cannot scrub. */
    keys[0x38]=0;key(0x23);keys[0x38]=0x80;next(0,0,0,0);
    next(0,0,0,1);assert(at==5000);next(0,0,0,-1);assert(!at);

    fresh();paused=1;keys[0x38]=0x80;next(0,0,0,0);next(474,6,0,0);
    next(0,0,1,0);assert(at==duration/2);next(0,0,0,0);assert(paused);
    paused=0;next(0,0,1,0);assert(paused);focused=0;input();assert(!paused);
    focused=1;next(0,0,1,0);assert(!paused);next(0,0,0,0);next(0,0,1,0);assert(paused);
    sample.valid=0;next(0,0,1,0);assert(!paused); /* Lost input cannot leave drag pause stuck. */
    sample.valid=1;next(0,0,1,0);assert(!paused);next(0,0,0,0);next(0,0,1,0);assert(paused);
    int calls=pause_calls;mode=0;input();assert(pause_calls==calls); /* No inactive-core mutation. */

    fresh();duration=0;keys[0x38]=0x80;next(0,0,0,0);next(474,6,0,0);
    calls=pause_calls;next(0,0,1,0);assert(!paused&&pause_calls==calls);
    assert(gp_demo_bar_draw(640,480));assert(!gp_demo_bar_draw(0,480));
    draw_ok=0;assert(!gp_demo_bar_draw(640,480));draw_ok=1;
    next(0,0,0,0);next(608,0,1,0);assert(!gp_demo_bar_visible()); /* Click hide. */
    gp_demo_bar_reset();assert(!gp_demo_bar_visible());
    puts("Demo bar: playback-only input, held/focus gating, bounded 64-bit seeks, drag pause ownership, visibility and render packets passed");
}
