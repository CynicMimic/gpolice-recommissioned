/* No physical device is opened. Feed the real generated OEM dispatcher into
 * the native effect methods and record what the Linux driver would receive. */
#include "host.h"
#include "win32hle.h"
#include "input_host.h"
#include "bindings.h"
#include "../../shared/stick_force.h"
#include "force_feedback.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <errno.h>
#include <linux/input.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>

void gp_register_input(void);
void sub_0048404C(void),sub_004846DC(void),sub_0048475C(void),sub_004848F0(void);
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
static int opens,closes,plays,stops,uploads,erases,next_id,denied,limited;
static struct ff_effect last;
static const char node[]="/dev/input/event99999";
enum { FAKE=12345 };
const char *__wrap_SDL_JoystickPath(SDL_Joystick *stick) {
    assert(!strcmp(SDL_JoystickName(stick),"Test flight stick"));
    return node;
}
int __wrap_open(const char *path,int flags,...) {
    (void)flags;
    assert(!strcmp(path,node));
    opens++;
    if(denied){errno=EACCES;return -1;}
    return FAKE;
}
int __wrap_close(int fd){assert(fd==FAKE);closes++;return 0;}
int __wrap_ioctl(int fd,unsigned long cmd,...) {
    assert(fd==FAKE);
    if(cmd==EVIOCRMFF){erases++;return 0;}
    va_list ap;va_start(ap,cmd);void *data=va_arg(ap,void *);va_end(ap);
    if(cmd==EVIOCGID)memset(data,0,sizeof(struct input_id));
    else if(cmd==EVIOCGEFFECTS)*(int*)data=9;
    else if(cmd==EVIOCSFF) {
        struct ff_effect *e=data;
        if(denied){errno=ENOSPC;return -1;}
        if(e->id<0)e->id=next_id++;
        last=*e;uploads++;
    } else {
        assert(_IOC_NR(cmd)==0x20+EV_FF);
        unsigned codes[]={FF_SINE,FF_PERIODIC,FF_CONSTANT,FF_SPRING,FF_SQUARE,FF_SAW_DOWN};
        for(unsigned i=0;i<(limited?2:6);i++)
            ((unsigned char*)data)[codes[i]/8]|=1u<<(codes[i]%8);
    }
    return 0;
}
ssize_t __wrap_write(int fd,const void *p,size_t n) {
    assert(fd==FAKE && n==sizeof(struct input_event));
    const struct input_event *e=p;
    assert(e->type==EV_FF && e->code<FF_GAIN);
    if(e->value)plays++;else stops++;
    return n;
}
static void send_mask(void (*call)(void),unsigned mask,int edx_value,int ebx_value) {
    uint32_t saved=g_esp;
    g_eax=mask;g_edx=edx_value;g_ebx=ebx_value;
    g_esp-=4;MEM32(g_esp)=0;
    call();
    assert(g_esp==saved);
}
static void focus(int event) {
    SDL_Event e={.type=SDL_WINDOWEVENT};e.window.event=event;
    assert(SDL_PushEvent(&e)==1);
}
int main(void) {
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT,"0x0000/0x0000");
    recomp_host_init();gp_register_input();
    assert(hle_vm_reserve(0x400000,0x200000)==0x400000);
    g_esp=0x5ff000;
    /* Phase lookup and partial DIEFFECT templates used by the original helpers. */
    uint32_t jump[]={0x4c4936,0x4c4a08,0x4c4936,0x4c4a12,0x4c4936,0x4c4a12,0x4c4936,0x4c4936};
    memcpy(hle_ptr(0x4c48f8),jump,sizeof jump);
    MEM32(0x526d64)=MEM32(0x526dcc)=MEM32(0x526e34)=52;
    assert(!SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER));
    SDL_VirtualJoystickDesc desc={.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION,
        .type=SDL_JOYSTICK_TYPE_FLIGHT_STICK,.naxes=2,.nbuttons=4,.name="Test flight stick"};
    int index=SDL_JoystickAttachVirtualEx(&desc);assert(index>=0);
    GPPadDevice devices[16];assert(index<gp_pad_devices(devices,16));
    GPConfig cfg;gp_config_defaults(&cfg);
    assert(!gp_config_set(&cfg,"Controller","Device",devices[index].id,NULL,0));
    gp_input_controller_configure(&cfg);gp_input_controller_actions(1,0);gp_input_force_flight(1);
    assert(!gp_force_active() && !opens);
    assert(!gp_config_set(&cfg,"Controller","ForceFeedback","true",NULL,0));
    assert(!gp_config_set(&cfg,"Controller","Vibration","false",NULL,0));
    denied=1;gp_input_controller_configure(&cfg);gp_input_controller_actions(1,0);gp_input_force_flight(1);
    assert(!gp_force_active() && opens==1);
    denied=0;gp_input_controller_configure(&cfg);gp_input_controller_actions(1,0);
    assert(!gp_force_active() && opens==2);
    gp_input_force_flight(1);
    assert(gp_force_active() && !MEM32(0x53da78) && !MEM32(0x53da7c));
    send_mask(sub_0048404C,1,0,0);
    assert(plays==1 && last.type==FF_PERIODIC && last.u.periodic.waveform==FF_SAW_DOWN);
    assert(last.u.periodic.period==70 && last.u.periodic.magnitude==6553);
    send_mask(sub_0048475C,1,0,0);assert(stops==1);
    send_mask(sub_0048404C,0x2000,0,5000);
    assert(last.u.periodic.waveform==FF_SQUARE && last.u.periodic.magnitude==8191);
    assert(last.replay.length==200);
    send_mask(sub_0048404C,0x1000,9000,10000);
    assert(last.type==FF_CONSTANT && last.direction==0x4000 && last.u.constant.level==16383);
    send_mask(sub_004846DC,0x1000,1,18000);
    assert(last.direction==0x8000);
    send_mask(sub_004846DC,0x1000,2,5000);
    assert(last.u.constant.level==8191);
    send_mask(sub_0048475C,0x1000,0,0);
    int stopped=plays;
    send_mask(sub_004846DC,0x1000,1,27000);
    assert(plays==stopped && !stick_playing(1,SDL_GetTicks()));
    send_mask(sub_0048404C,0x8000,0,0);
    assert(last.type==FF_SPRING && last.u.condition[1].right_coeff==16383);
    send_mask(sub_004848F0,0,0,0);
    for(unsigned i=0;i<STICK_SLOTS;i++)assert(!stick_playing(i,SDL_GetTicks()));
    send_mask(sub_0048404C,0x1000000,0,0);
    assert(last.u.periodic.waveform==FF_SINE && last.replay.length==200);
    assert(last.u.periodic.period==200 && last.u.periodic.magnitude==7372);
    /* The remaining dispatcher masks share and reprogram the same objects. */
    unsigned masks[]={2,4,8,16,32,0x200,0x400,0x10000,0x80000,0x100000,0x200000,0x400000,0x800000};
    for(unsigned i=0;i<sizeof masks/sizeof *masks;i++) {
        int previous=plays;
        send_mask(sub_004848F0,0,0,0);
        send_mask(sub_0048404C,masks[i],0,0);
        assert(plays>previous);
        send_mask(sub_0048475C,masks[i],0,0);
    }
    send_mask(sub_0048404C,1,0,0);
    int before=stops;focus(SDL_WINDOWEVENT_FOCUS_LOST);
    assert(!gp_force_active() && stops>before);
    focus(SDL_WINDOWEVENT_FOCUS_GAINED);assert(!gp_force_active());
    gp_input_force_flight(1);send_mask(sub_0048404C,1,0,0);
    gp_input_force_flight(0);assert(!gp_force_active() && !stick_playing(2,SDL_GetTicks()));
    gp_input_force_flight(1);send_mask(sub_0048404C,1,0,0);
    gp_input_controller_movie_skip(1);assert(!gp_force_active());
    gp_input_controller_movie_skip(0);
    gp_input_force_flight(1);send_mask(sub_0048404C,1,0,0);
    gp_input_shutdown_feedback();assert(!gp_force_active() && !stick_connected() && closes==1);
    limited=1;gp_input_controller_configure(&cfg);gp_input_controller_actions(1,0);gp_input_force_flight(1);
    send_mask(sub_0048404C,1,0,0);
    assert(last.u.periodic.waveform==FF_SINE && last.u.periodic.period==70);
    before=plays;
    send_mask(sub_0048404C,0x1000,0,10000);
    send_mask(sub_0048404C,0x8000,0,0);
    assert(plays==before && stick_playing(2,SDL_GetTicks()));
    denied=1;before=plays;send_mask(sub_0048404C,0x80000,0,0);assert(plays==before);
    denied=0;
    assert(!SDL_JoystickDetachVirtual(index));
    gp_input_controller_actions(1,0);
    assert(!gp_force_active() && !stick_connected() && closes==2 && erases>0);
    /* No effect may survive a broken flight loop indefinitely. */
    assert(!stick_open(node,0,0,0));
    assert(!stick_open("/dev/input/event1/other",0,0,100));
    assert(stick_open(node,0,0,100));
    StickForce f={STICK_SINE,UINT32_MAX,50000,.gain=10000,.magnitude=10000};
    assert(stick_play(0,&f,0,0) && last.u.periodic.magnitude==32767);
    before=plays;
    stick_refresh(1500);assert(plays==before+1 && stick_playing(0,1500));
    stick_refresh(3800);assert(!stick_playing(0,3800) && plays==before+1);
    stick_close();
    printf("OEM stick effects: %d uploads, %d starts, %d stops, %d erases\n",uploads,plays,stops,erases);
}
