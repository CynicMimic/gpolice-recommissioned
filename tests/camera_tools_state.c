#include "camera_tools_state.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static struct gp_camera_state state;
static uint8_t keys[256];static unsigned now=1000,generation=1;
static struct gp_input_sample sample={0,0,0,0,1,1,1};
static struct gp_camera_context context={0,1,0,1,1,0,1};
static struct gp_camera_action step(unsigned ms) {now+=ms;context.now=now;return gp_camera_state_input(&state,keys,&sample,generation,context);}
static void press(unsigned scan,int down) {keys[scan]=down?0x80:0;}
static void seed(void) {
    int32_t p[3]={10,20,30};int16_t m[9]={16384,0,0,0,16384,0,0,0,16384};
    gp_camera_state_pose(&state,p,m,now);
}
static void near_at(double a,double b,double e,unsigned line) {
    if(fabs(a-b)>=e){fprintf(stderr,"line %u: %.12g != %.12g (tolerance %.12g)\n",line,a,b,e);abort();}
}
#define near(a,b,e) near_at(a,b,e,__LINE__)
int main(void) {
    const double pi=3.14159265358979323846;unsigned cases=0;
    for(int yaw=-180;yaw<=180;yaw+=13)for(int pitch=-89;pitch<=89;pitch+=7) {
        GPCameraPose p={{0,0,0},yaw*pi/180,pitch*pi/180},q;int16_t m[9];int32_t origin[3]={0};
        gp_camera_matrix(&p,m);gp_camera_seed(&q,origin,m);
        near(remainder(q.yaw-p.yaw,2*pi),0,0.002);near(q.pitch,p.pitch,0.0001);
        for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b) {
            double dot=0;for(unsigned c=0;c<3;++c)dot+=(double)m[a*3+c]*m[b*3+c]/268435456.0;
            near(dot,a==b?1:0,0.00015);
        }
        gp_camera_step(&p,0,0,1,1,1,1,100);
        near(hypot(hypot(p.position[0],p.position[1]),p.position[2]),100,1e-8);++cases;
    }
    GPCameraPose p={{0},0,0},q=p;gp_camera_step(&p,2400,0,1,0,0,0,0);near(p.yaw,0,1e-12);
    for(unsigned i=0;i<1000;++i)gp_camera_step(&q,1,1,1,0,0,0,0);
    gp_camera_step(&p,1000,1000,1,0,0,0,0);near(p.yaw,q.yaw,1e-12);near(p.pitch,q.pitch,1e-12);
    double limit=p.pitch;gp_camera_step(&p,0,-1,1,0,0,0,0);assert(p.pitch<limit);
    for(unsigned w=640;w<=8192;w+=127)for(unsigned slot=0;slot<12;++slot) {
        unsigned f=gp_camera_focal(w,slot);
        if(f)near(f,w/(2*tan((slot+1)*5*pi/180)),0.502); /* Integer focal rounding. */
    }
    assert(!gp_camera_focal(639,0)&&!gp_camera_focal(8193,0)&&!gp_camera_focal(3200,12));
    gp_camera_state_configure(&state,1,30000,100,0,1,1);seed();step(1);
    press(0x3c,1);assert(step(1).suppress&&state.active);press(0x3c,0);step(1);
    press(0x11,1);assert(step(100).suppress);near(state.pose.position[2],3030,1e-8);
    double z=state.pose.position[2];context.paused=1;assert(!step(1000).suppress);near(state.pose.position[2],z,1e-8);
    context.paused=0;step(1);step(100);near(state.pose.position[2],z,1e-8);
    press(0x11,0);step(1);press(0x11,1);step(100);near(state.pose.position[2],z+3000,1e-8);
    context.focused=0;++generation;sample.generation=generation;step(5000);context.focused=1;step(1);step(100);
    near(state.pose.position[2],z+3000,1e-8);press(0x11,0);step(1);
    sample.x=200;step(10);near(state.pose.yaw,pi/6,1e-10);sample.x=0;
    press(0x1b,1);step(1);assert(state.speed==60000);step(1);assert(state.speed==60000);press(0x1b,0);step(1);
    press(0x3d,1);step(1);assert(!state.hud_visible);press(0x3d,0);step(1);
    press(0x53,1);assert(step(1).fov_slot==11);assert(step(1).fov_slot==-1);press(0x53,0);step(1);
    press(0x3c,1);press(0x21,1);sample.buttons=1;
    struct gp_camera_action a=step(1);assert(a.return_cockpit&&a.suppress&&!state.active);
    press(0x3c,0);press(0x21,0);sample.valid=0;sample.buttons=0;
    assert(step(1).suppress&&state.release_gate);
    sample.valid=1;assert(step(1).suppress&&!state.release_gate);assert(!step(1).suppress);
    seed();press(0x3c,1);step(1);assert(state.active);press(0x3c,0);step(1);
    context.ordinary=0;assert(!step(1).suppress&&!state.active&&state.release_gate);
    gp_camera_state_end(&state);assert(!state.pose_seen&&!state.active&&!state.release_gate&&!state.fov_degrees);
    context.ordinary=1;press(0x3c,1);step(1);assert(!state.active);
    gp_camera_state_configure(&state,0,0,999,1,1,1);assert(state.speed==30000&&state.sensitivity==100);
    memset(keys,0,sizeof keys);step(1);press(0x3d,1);step(1);assert(!state.hud_visible);
    /* Time-stop works independently of detachment, on an edge, and keeps
     * the existing HUD/FOV/camera path live. Resume waits for held fire. */
    gp_camera_state_configure(&state,1,30000,100,0,1,1);
    memset(keys,0,sizeof keys);context=(struct gp_camera_context){0,1,0,1,1,0,1};
    seed();step(1);press(0x14,1);assert(step(1).suppress&&state.timestopped);
    assert(step(500).suppress&&state.timestopped);press(0x14,0);step(1);
    press(0x3d,1);step(1);assert(!state.hud_visible);press(0x3d,0);step(1);
    press(0x49,1);assert(step(1).fov_slot==8);press(0x49,0);step(1);
    seed();press(0x3c,1);step(1);assert(state.active&&state.timestopped);press(0x3c,0);step(1);
    press(0x39,1);step(100);assert(state.pose.position[1]>20);press(0x39,0);step(1);
    double high=state.pose.position[1];press(0x1d,1);step(100);assert(state.pose.position[1]<high);
    press(0x1d,0);step(1);press(0x3c,1);step(1);assert(!state.active&&state.timestopped);
    press(0x3c,0);step(1);press(0x21,1);press(0x14,1);assert(step(1).suppress&&!state.timestopped);
    press(0x14,0);assert(step(1).suppress);press(0x21,0);assert(step(1).suppress);assert(!step(1).suppress);
    context.can_timestop=0;press(0x14,1);step(1);assert(!state.timestopped);press(0x14,0);step(1);
    context.can_timestop=1;context.focused=0;press(0x14,1);step(1);context.focused=1;
    step(1);assert(!state.timestopped);press(0x14,0);step(1);press(0x14,1);step(1);assert(state.timestopped);
    context.paused=1;step(1);assert(state.timestopped);context.paused=0;context.ordinary=0;
    step(1);assert(!state.timestopped);gp_camera_state_end(&state);assert(!state.timestopped);
    printf("Camera math %u pose cases plus movement/normalization/FOV and detach/pause/focus/held-input/end state passed\n",cases);
}
