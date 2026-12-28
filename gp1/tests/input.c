#include "host.h"
#include "win32hle.h"
#include "../src/input_host.h"
#include "../src/mouse_menu.h"
#include "../src/bindings.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void gp_register_input(void);
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
static uint32_t method(uint32_t o,unsigned slot,int n,uint32_t *args) {
    uint32_t all[8]={o};memcpy(all+1,args,n*4);
    return hle_call_guest(MEM32(MEM32(o)+slot*4),n+1,all);
}
static unsigned enum_calls,enum_stop;
static uint32_t enum_context,enum_types;
static void enum_callback(void) {
    uint32_t p=A32(0);assert(A32(1)==enum_context && MEM32(p)==580);
    uint32_t t=MEM32(p+36)&0xff;assert(t==2 || t==3);enum_types|=1u<<t;
    assert(MEM32(p+4)==(t==2?0x6f1d2b60u:0x6f1d2b61u));
    assert(!memcmp(hle_ptr(p+4),hle_ptr(p+20),16));
    assert(*(char*)hle_ptr(p+40) && *(char*)hle_ptr(p+300));
    enum_calls++;RET(enum_calls==enum_stop?0:1,2);
}
static void push_key(uint32_t type,SDL_Scancode scan) {
    SDL_Event e;SDL_zero(e);e.type=type;e.key.keysym.scancode=scan;assert(SDL_PushEvent(&e)==1);
}
static void push_focus(uint8_t event) {
    SDL_Event e;SDL_zero(e);e.type=SDL_WINDOWEVENT;e.window.event=event;assert(SDL_PushEvent(&e)==1);
}
static uint32_t setup(uint32_t input,int mouse) {
    uint32_t g=hle_va(hle_alloc(16)),out=hle_va(hle_alloc(4));
    static const uint8_t tail[12]={0xa0,0xd5,0xcf,0x11,0xbf,0xc7,0x44,0x45,0x53,0x54,0,0};
    MEM32(g)=mouse?0x6f1d2b60:0x6f1d2b61;memcpy(hle_ptr(g+4),tail,12);
    uint32_t a[]={g,out,0};assert(!method(input,3,3,a));uint32_t dev=MEM32(out);
    uint32_t f=hle_va(hle_alloc(24)),objects=hle_va(hle_alloc(4096)),n=mouse?7:256;
    MEM32(f)=24;MEM32(f+4)=16;MEM32(f+8)=2;MEM32(f+12)=mouse?16:256;MEM32(f+16)=n;MEM32(f+20)=objects;
    for(unsigned i=0;i<n;i++){MEM32(objects+i*16+4)=mouse?(i<3?i*4:9+i):i;MEM32(objects+i*16+8)=mouse?(i<3?3:12):((i<<8)|12);}
    a[0]=f;assert(!method(dev,11,1,a));a[0]=0;a[1]=10;assert(!method(dev,13,2,a));
    uint32_t prop=hle_va(hle_alloc(20));MEM32(prop)=20;MEM32(prop+4)=16;MEM32(prop+16)=4;
    a[0]=1;a[1]=prop;assert(!method(dev,6,2,a));assert(!method(dev,7,0,a));return dev;
}
/* Two different raw layouts deliver the same physical positions through SDL's
 * mapping API. The second device has rearranged buttons, swapped trigger
 * axes and a hardware hat. Nothing is sent to a system input device. */
static SDL_Joystick *open_test_pad(int shuffled, int *index) {
    SDL_JoystickType type = shuffled ? SDL_JOYSTICK_TYPE_UNKNOWN : SDL_JOYSTICK_TYPE_GAMECONTROLLER;
    *index = SDL_JoystickAttachVirtual(type, 6, 15, 1);
    assert(*index >= 0);
    if (shuffled) {
        char guid[33], mapping[512];
        SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(*index), guid, sizeof guid);
        snprintf(mapping, sizeof mapping,
                 "%s,Reordered USB fixture,a:b6,b:b7,x:b3,y:b1,back:b2,start:b5,"
                 "leftshoulder:b9,rightshoulder:b12,leftstick:b8,rightstick:b13,"
                 "dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,"
                 "leftx:a4,lefty:a2,rightx:a3,righty:a5,lefttrigger:a1,righttrigger:a0,", guid);
        assert(SDL_GameControllerAddMapping(mapping) >= 0);
    }
    assert(SDL_IsGameController(*index));
    SDL_Joystick *stick = SDL_JoystickOpen(*index);
    assert(stick && SDL_JoystickIsVirtual(*index));
    return stick;
}

static void pad_button(SDL_Joystick *stick, int button, int pressed) {
    assert(SDL_JoystickSetVirtualButton(stick, button, (Uint8)pressed) == 0);
    SDL_GameControllerUpdate();
}

static void pad_axis(SDL_Joystick *stick, int axis, Sint16 value) {
    assert(SDL_JoystickSetVirtualAxis(stick, axis, value) == 0);
    SDL_GameControllerUpdate();
}

static struct { unsigned low,high,calls; } motors;
static int SDLCALL record_rumble(void *unused,Uint16 low,Uint16 high) {
    (void)unused;motors.low=low;motors.high=high;++motors.calls;return 0;
}
static void check_rumble(int mapped) {
    SDL_VirtualJoystickDesc desc={0};
    desc.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
    desc.type=mapped?SDL_JOYSTICK_TYPE_GAMECONTROLLER:SDL_JOYSTICK_TYPE_FLIGHT_STICK;
    desc.name=mapped?"Rumble controller":"Rumble raw joystick";
    desc.naxes=6;desc.nbuttons=15;desc.Rumble=record_rumble;
    int index=SDL_JoystickAttachVirtualEx(&desc);
    assert(index>=0 && !!SDL_IsGameController(index)==mapped);
    SDL_Joystick *stick=SDL_JoystickOpen(index);assert(stick);
    GPPadDevice devices[16];
    assert(index<gp_pad_devices(devices,16));
    GPConfig config;gp_config_defaults(&config);
    assert(!gp_config_set(&config,"Controller","Device",devices[index].id,NULL,0));
    /* Enabling stick forces must leave ordinary rumble devices alone. */
    assert(!gp_config_set(&config,"Controller","ForceFeedback","true",NULL,0));
    gp_input_controller_configure(&config);
    gp_input_controller_actions(1,0);
    push_key(SDL_KEYDOWN,SDL_SCANCODE_F9);
    unsigned before=motors.calls;
    gp_input_controller_rumble(14000,45);assert(motors.calls==before);
    push_key(SDL_KEYUP,SDL_SCANCODE_F9);
    pad_button(stick,0,1);
    gp_input_controller_rumble(14000,45);assert(motors.low==14000 && motors.high==7000);
    gp_input_controller_rumble(30000,100);assert(motors.low==30000 && motors.high==15000);
    SDL_Event mouse={.type=SDL_MOUSEMOTION};mouse.motion.xrel=1;
    assert(SDL_PushEvent(&mouse)==1);
    gp_input_controller_rumble(50000,150);assert(motors.low==30000);
    gp_input_controller_rumble(0,0);assert(!motors.low && !motors.high);
    pad_button(stick,0,0);pad_button(stick,0,1);
    gp_input_controller_rumble(50000,150);assert(motors.low==50000 && motors.high==25000);
    push_focus(SDL_WINDOWEVENT_FOCUS_LOST);assert(!motors.low && !motors.high);
    gp_input_controller_rumble(14000,45);assert(!motors.low);
    push_focus(SDL_WINDOWEVENT_FOCUS_GAINED);
    assert(!gp_config_set(&config,"Controller","Vibration","false",NULL,0));
    gp_input_controller_configure(&config);gp_input_controller_actions(1,0);
    pad_button(stick,0,0);pad_button(stick,0,1);
    gp_input_controller_rumble(14000,45);assert(!motors.low && !motors.high);
    assert(!SDL_JoystickDetachVirtual(index));SDL_JoystickClose(stick);
    gp_input_controller_actions(0,0);
}
static void assert_flight_press(SDL_Joystick *stick, int button, unsigned mask, int edge) {
    pad_button(stick, button, 1);
    assert(gp_input_controller_actions(1,0) == (GP_PAD_WOJ_ACTIVE | mask));
    assert(gp_input_controller_actions(1,0) == (GP_PAD_WOJ_ACTIVE | (edge ? 0u : mask)));
    pad_button(stick, button, 0);
    assert(gp_input_controller_actions(1,0) == GP_PAD_WOJ_ACTIVE);
}

static void check_binding_devices(uint32_t mouse,uint32_t out) {
    GPConfig c;gp_config_defaults(&c);
    int i0,i1;SDL_Joystick *first=open_test_pad(0,&i0),*second=open_test_pad(1,&i1);
    GPPadDevice devices[16];int count=gp_pad_devices(devices,16);
    assert(count>1 && count<=16 && strcmp(devices[i0].id,devices[i1].id));
    assert(!gp_config_set(&c,"Controller","Device",devices[i1].id,NULL,0));
    assert(!gp_config_set(&c,"PadMap","Fire","1",NULL,0));
    assert(!gp_config_set(&c,"DebugMouse","TimeStop","259",NULL,0));
    gp_input_controller_configure(&c);
    pad_axis(second,0,-32768);pad_axis(second,1,-32768);
    assert(gp_input_controller_actions(1,0)==GP_PAD_WOJ_ACTIVE);
    pad_button(first,0,1);assert(gp_input_controller_actions(1,0)==GP_PAD_WOJ_ACTIVE);
    assert(gp_pad_preview(devices[i1].id));
    gp_binding_capture_begin(1);
    pad_button(second,6,1);int key,btn,pad;
    assert(gp_binding_capture_read(&key,&btn,&pad) && pad==1 && !btn && !key);
    assert(gp_input_controller_actions(1,0)==(GP_PAD_WOJ_ACTIVE|GP_PAD_PRIMARY_FIRE));
    pad_button(second,6,0);gp_binding_capture_begin(1);
    pad_axis(second,3,-32768);assert(gp_binding_capture_read(&key,&btn,&pad) && pad==68);
    gp_binding_capture_end();gp_pad_end_preview();
    assert(!SDL_JoystickDetachVirtual(i1));SDL_JoystickClose(second);
    assert(!gp_input_controller_actions(1,0)); /* Never transfer to held pad 1. */
    assert(!SDL_JoystickDetachVirtual(i0));SDL_JoystickClose(first);

    uint32_t state[]={16,out};uint32_t acquired=method(mouse,7,0,state);
    assert(acquired==0 || acquired==1);
    SDL_Event event={0};event.type=SDL_MOUSEBUTTONDOWN;event.button.button=255;
    gp_binding_capture_begin(0);assert(SDL_PushEvent(&event)==1);
    assert(gp_binding_capture_read(&key,&btn,&pad) && btn==259);
    assert(!method(mouse,9,2,state));struct gp_input_sample sample;
    gp_input_last_mouse(&sample);assert(sample.extra_buttons[31]&64);
    uint8_t debug[256]={0};debug[60]=0x80;gp_input_debug_keys(debug,0);
    assert(debug[20]==0x80 && !debug[60]); /* Unbound F2, mapped mouse 255. */
    event.type=SDL_MOUSEBUTTONUP;assert(SDL_PushEvent(&event)==1);
    SDL_zero(event);event.type=SDL_MOUSEWHEEL;event.wheel.preciseX=-.5f;
    assert(SDL_PushEvent(&event)==1 && SDL_PushEvent(&event)==1);
    assert(gp_binding_capture_read(&key,&btn,&pad) && btn==11);
    assert(!method(mouse,9,2,state));gp_input_last_mouse(&sample);assert(sample.wheel_x==-120);
    gp_binding_capture_end();assert(!method(mouse,8,0,state));
}

static uint32_t modern_actions(void) {
    uint32_t mask=gp_input_controller_actions(1,0);
    assert(mask & GP_PAD_WOJ_ACTIVE);
    return mask & ~GP_PAD_WOJ_ACTIVE;
}

static void check_modern_pad(uint32_t keyboard, uint32_t out, int shuffled) {
    int index;
    SDL_Joystick *stick=open_test_pad(shuffled,&index);
    int confirm=shuffled?6:SDL_CONTROLLER_BUTTON_A, back=shuffled?7:SDL_CONTROLLER_BUTTON_B;
    int lb=shuffled?9:SDL_CONTROLLER_BUTTON_LEFTSHOULDER, rb=shuffled?12:SDL_CONTROLLER_BUTTON_RIGHTSHOULDER;
    int lt=shuffled?1:SDL_CONTROLLER_AXIS_TRIGGERLEFT, rt=shuffled?0:SDL_CONTROLLER_AXIS_TRIGGERRIGHT;
    int ly=shuffled?2:SDL_CONTROLLER_AXIS_LEFTY, rx=shuffled?3:SDL_CONTROLLER_AXIS_RIGHTX;
    int ry=shuffled?5:SDL_CONTROLLER_AXIS_RIGHTY;
    uint32_t state[]={256,out};
    pad_axis(stick,lt,-32768); pad_axis(stick,rt,-32768);
    assert(!gp_input_controller_actions(0,0));
    assert(!method(keyboard,9,2,state));
    pad_button(stick,confirm,1);
    assert(!method(keyboard,9,2,state) && MEM8(out+28)==0x80);
    pad_button(stick,confirm,0); pad_button(stick,back,1);
    assert(!method(keyboard,9,2,state) && MEM8(out+1)==0x80);
    pad_button(stick,back,0);
    pad_axis(stick,ly,20000);
    assert(!method(keyboard,9,2,state) && MEM8(out+0xd0)==0x80);
    assert(gp_menu_uses_gamepad());
    pad_axis(stick,ly,0);
    SDL_Event motion={.type=SDL_MOUSEMOTION};motion.motion.xrel=1;
    assert(SDL_PushEvent(&motion)==1 && !gp_menu_uses_gamepad());
    assert(!modern_actions());

    pad_axis(stick,ly,-32768); pad_button(stick,lb,1); pad_axis(stick,rt,32767);
    assert(modern_actions()==(0x100|GP_PAD_STRAFE_LEFT|GP_PAD_PRIMARY_FIRE));
    pad_button(stick,lb,0); pad_button(stick,rb,1); pad_axis(stick,ly,32767);
    assert(modern_actions()==(0x20|GP_PAD_STRAFE_RIGHT|GP_PAD_PRIMARY_FIRE));
    pad_axis(stick,rt,-32768); pad_button(stick,rb,0); pad_axis(stick,ly,0);
    pad_axis(stick,lt,32767);
    assert(modern_actions()==GP_PAD_SECONDARY_FIRE);
    assert(modern_actions()==GP_PAD_SECONDARY_FIRE);
    pad_axis(stick,lt,-32768);
    assert(!modern_actions());
    for(int right=0;right<2;right++) {
        int button=right?SDL_CONTROLLER_BUTTON_DPAD_RIGHT:SDL_CONTROLLER_BUTTON_DPAD_LEFT;
        if(shuffled)assert(!SDL_JoystickSetVirtualHat(stick,0,right?SDL_HAT_RIGHT:SDL_HAT_LEFT));
        else pad_button(stick,button,1);
        SDL_GameControllerUpdate();
        assert(modern_actions()==(right?GP_PAD_CYCLE_SECONDARY:GP_PAD_PREV_SECONDARY));
        assert(!modern_actions());
        if(shuffled)assert(!SDL_JoystickSetVirtualHat(stick,0,SDL_HAT_CENTERED));
        else pad_button(stick,button,0);
        SDL_GameControllerUpdate();
    }
    for(int down=0;down<2;down++) {
        int button=down?SDL_CONTROLLER_BUTTON_DPAD_DOWN:SDL_CONTROLLER_BUTTON_DPAD_UP;
        if(shuffled) assert(SDL_JoystickSetVirtualHat(stick,0,down?SDL_HAT_DOWN:SDL_HAT_UP)==0);
        else pad_button(stick,button,1);
        SDL_GameControllerUpdate();
        assert(modern_actions()==(down?8u:0x40u));
        if(shuffled) assert(SDL_JoystickSetVirtualHat(stick,0,SDL_HAT_CENTERED)==0);
        else pad_button(stick,button,0);
        SDL_GameControllerUpdate();
    }
    pad_button(stick,shuffled?8:SDL_CONTROLLER_BUTTON_LEFTSTICK,1);
    pad_button(stick,shuffled?13:SDL_CONTROLLER_BUTTON_RIGHTSTICK,1);
    pad_button(stick,shuffled?2:SDL_CONTROLLER_BUTTON_BACK,1);
    assert(modern_actions()==(4|0x80|0x2000));
    assert(modern_actions()==4);
    pad_button(stick,shuffled?8:SDL_CONTROLLER_BUTTON_LEFTSTICK,0);
    pad_button(stick,shuffled?13:SDL_CONTROLLER_BUTTON_RIGHTSTICK,0);
    pad_button(stick,shuffled?2:SDL_CONTROLLER_BUTTON_BACK,0);
    pad_axis(stick,rx,26000); pad_axis(stick,ry,-26000);
    modern_actions(); SDL_Delay(25);
    assert(!modern_actions());
    int yaw,pitch; gp_input_controller_look(&yaw,&pitch);
    assert(yaw>0 && pitch<0); /* PC positive pitch lowers the nose. */
    assert(!SDL_JoystickDetachVirtual(index));SDL_JoystickClose(stick);
    assert(!gp_input_controller_actions(1,0));
}

static void check_woj_pad(uint32_t keyboard, uint32_t out, int shuffled, int analog2, int inverted) {
    int index;
    SDL_Joystick *stick = open_test_pad(shuffled, &index);
    int south = shuffled ? 6 : SDL_CONTROLLER_BUTTON_A;
    int east = shuffled ? 7 : SDL_CONTROLLER_BUTTON_B;
    int west = shuffled ? 3 : SDL_CONTROLLER_BUTTON_X;
    int north = shuffled ? 1 : SDL_CONTROLLER_BUTTON_Y;
    int right_shoulder = shuffled ? 12 : SDL_CONTROLLER_BUTTON_RIGHTSHOULDER;
    int left_trigger = shuffled ? 1 : SDL_CONTROLLER_AXIS_TRIGGERLEFT;
    int right_trigger = shuffled ? 0 : SDL_CONTROLLER_AXIS_TRIGGERRIGHT;
    uint32_t keyboard_state[] = {256, out};
    pad_axis(stick, left_trigger, -32768);
    pad_axis(stick, right_trigger, -32768);
    assert(!gp_input_controller_actions(0,0));
    assert(!method(keyboard,9,2,keyboard_state)); /* First neutral menu poll after attachment. */

    pad_button(stick, south, 1);
    assert(!method(keyboard,9,2,keyboard_state) && MEM8(out+28)==0x80);
    assert(gp_input_controller_actions(1,0)==GP_PAD_WOJ_ACTIVE); /* Held menu confirm cannot thrust. */
    pad_button(stick, south, 0);
    assert(gp_input_controller_actions(1,0)==GP_PAD_WOJ_ACTIVE);
    int lb = shuffled ? 9 : SDL_CONTROLLER_BUTTON_LEFTSHOULDER;
    int back = shuffled ? 2 : SDL_CONTROLLER_BUTTON_BACK;
    assert_flight_press(stick,lb,0x40,0);
    assert_flight_press(stick,shuffled ? 8 : SDL_CONTROLLER_BUTTON_LEFTSTICK,0x4,0);
    assert_flight_press(stick,shuffled ? 13 : SDL_CONTROLLER_BUTTON_RIGHTSTICK,0x80,1);
    assert_flight_press(stick,back,0x2000,1);
    assert_flight_press(stick,right_shoulder,GP_PAD_CYCLE_SECONDARY,1);
    if (analog2) {
        int rx = shuffled ? 3 : SDL_CONTROLLER_AXIS_RIGHTX;
        int ry = shuffled ? 5 : SDL_CONTROLLER_AXIS_RIGHTY;
        pad_axis(stick,rx,-32768);
        pad_axis(stick,ry,-32768);
        assert(gp_input_controller_actions(1,0)==(GP_PAD_WOJ_ACTIVE|GP_PAD_STRAFE_LEFT|0x100));
        pad_axis(stick,rx,32767);
        pad_axis(stick,ry,32767);
        assert(gp_input_controller_actions(1,0)==(GP_PAD_WOJ_ACTIVE|GP_PAD_STRAFE_RIGHT|0x20));
        pad_axis(stick,rx,0);
        pad_axis(stick,ry,0);
    } else {
        assert_flight_press(stick,south,0x100,0);
        assert_flight_press(stick,north,0x20,0);
        assert_flight_press(stick,west,GP_PAD_PRIMARY_FIRE,0);
        assert_flight_press(stick,east,GP_PAD_SECONDARY_FIRE,0);
    }
    pad_axis(stick,left_trigger,32767);
    unsigned left = analog2 ? GP_PAD_SECONDARY_FIRE : GP_PAD_STRAFE_LEFT;
    unsigned right = analog2 ? GP_PAD_PRIMARY_FIRE : GP_PAD_STRAFE_RIGHT;
    assert(gp_input_controller_actions(1,0)==(GP_PAD_WOJ_ACTIVE|left));
    pad_axis(stick,right_trigger,32767);
    unsigned both = analog2 ? (left | right) : 0x40; /* Analog 1 hover chord. */
    assert(gp_input_controller_actions(1,0)==(GP_PAD_WOJ_ACTIVE|both));
    pad_axis(stick,left_trigger,-32768);
    assert(gp_input_controller_actions(1,0)==(GP_PAD_WOJ_ACTIVE|right));
    pad_axis(stick,right_trigger,-32768);

    int lx = shuffled ? 4 : SDL_CONTROLLER_AXIS_LEFTX;
    int ly = shuffled ? 2 : SDL_CONTROLLER_AXIS_LEFTY;
    int yaw=0,pitch=0;
    pad_axis(stick,lx,32767);
    pad_axis(stick,ly,-32768);
    gp_input_controller_actions(1,0);
    SDL_Delay(25);
    gp_input_controller_actions(1,0);
    gp_input_controller_look(&yaw,&pitch);
    assert(yaw>0 && (inverted ? pitch<0 : pitch>0));
    gp_input_controller_look(&yaw,&pitch);
    assert(!yaw && !pitch); /* No second consumption of an analog sample. */
    pad_axis(stick,lx,0);
    pad_axis(stick,ly,0);

    if (shuffled) assert(SDL_JoystickSetVirtualHat(stick,0,SDL_HAT_UP)==0);
    else pad_button(stick,SDL_CONTROLLER_BUTTON_DPAD_UP,1);
    SDL_GameControllerUpdate();
    assert(gp_input_controller_actions(1,0)==(GP_PAD_WOJ_ACTIVE|(inverted ? 0x1000u : 0x400u)));
    if (shuffled) assert(SDL_JoystickSetVirtualHat(stick,0,SDL_HAT_CENTERED)==0);
    else pad_button(stick,SDL_CONTROLLER_BUTTON_DPAD_UP,0);
    SDL_GameControllerUpdate();

    assert(!gp_input_controller_actions(0,0));
    assert(!method(keyboard,9,2,keyboard_state));
    if (shuffled) assert(SDL_JoystickSetVirtualHat(stick,0,SDL_HAT_DOWN)==0);
    else pad_button(stick,SDL_CONTROLLER_BUTTON_DPAD_DOWN,1);
    SDL_GameControllerUpdate();
    assert(!gp_input_controller_actions(0,0));
    assert(!method(keyboard,9,2,keyboard_state) && MEM8(out+0xd0)==0x80);
    if (shuffled) assert(SDL_JoystickSetVirtualHat(stick,0,SDL_HAT_CENTERED)==0);
    else pad_button(stick,SDL_CONTROLLER_BUTTON_DPAD_DOWN,0);
    SDL_GameControllerUpdate();
    assert(!method(keyboard,9,2,keyboard_state) && !MEM8(out+0xd0));

    gp_input_menu_pointer(1);
    pad_button(stick,north,1);
    assert(!method(keyboard,9,2,keyboard_state) && MEM8(out+1)==0x80);
    pad_button(stick,north,0);
    pad_button(stick,south,1);
    assert(!method(keyboard,9,2,keyboard_state) && MEM8(out+28)==0x80);
    pad_button(stick,south,0);
    gp_input_menu_pointer(0);

    assert(gp_input_controller_actions(1,0)==GP_PAD_WOJ_ACTIVE);
    pad_button(stick,lb,1);
    assert(gp_input_controller_actions(1,0)==(GP_PAD_WOJ_ACTIVE|0x40));
    push_focus(SDL_WINDOWEVENT_FOCUS_LOST);
    assert(!gp_input_controller_actions(1,0));
    push_focus(SDL_WINDOWEVENT_FOCUS_GAINED);
    assert(!method(keyboard,7,0,keyboard_state));
    assert(gp_input_controller_actions(1,0)==GP_PAD_WOJ_ACTIVE);
    pad_button(stick,lb,0);
    assert(gp_input_controller_actions(1,0)==GP_PAD_WOJ_ACTIVE);
    pad_button(stick,lb,1);
    assert(gp_input_controller_actions(1,0)==(GP_PAD_WOJ_ACTIVE|0x40));
    assert(!SDL_JoystickDetachVirtual(index));
    SDL_JoystickClose(stick);
    assert(!gp_input_controller_actions(1,0));
}

int main(void) {
    recomp_host_init();gp_register_input();
    uint32_t out=hle_va(hle_alloc(512)),args[]={0,0x500,out,0};
    assert(!hle_call_guest(hle_resolve("DirectInputCreateA"),4,args));uint32_t di=MEM32(out);
    static const win32hle_shim callbacks[]={{"test.EnumDI",enum_callback},{NULL,NULL}};
    win32hle_register(callbacks);enum_context=out+500;
    uint32_t enumeration[]={0,hle_resolve("test.EnumDI"),enum_context,0};
    assert(!method(di,4,4,enumeration));assert(enum_calls==2 && enum_types==12);
    enum_calls=enum_types=0;enum_stop=1;
    assert(!method(di,4,4,enumeration));assert(enum_calls==1);
    enum_calls=enum_types=enum_stop=0;enumeration[0]=3;
    assert(!method(di,4,4,enumeration));assert(enum_calls==1 && enum_types==8);
    enum_calls=0;enumeration[0]=4;
    assert(!method(di,4,4,enumeration) && !enum_calls); /* no fictional joystick */
    enumeration[0]=0;enumeration[3]=0x100;
    assert(!method(di,4,4,enumeration) && !enum_calls); /* no force-feedback device */
    enumeration[3]=0x80000000u;assert(method(di,4,4,enumeration)==0x80070057u);
    uint32_t mouse=setup(di,1),keyboard=setup(di,0);
    SDL_Event e;SDL_zero(e);e.type=SDL_MOUSEMOTION;e.motion.xrel=12;e.motion.yrel=-9;assert(SDL_PushEvent(&e)==1);
    SDL_zero(e);e.type=SDL_KEYDOWN;e.key.keysym.scancode=SDL_SCANCODE_RCTRL;assert(SDL_PushEvent(&e)==1);
    args[0]=16;args[1]=out;assert(!method(mouse,9,2,args));assert(MEM32(out)==12 && (int32_t)MEM32(out+4)==-9);
    struct gp_input_sample observed;gp_input_last_mouse(&observed);
    assert(observed.valid && observed.x==12 && observed.y==-9);
    unsigned serial=observed.serial;gp_input_last_mouse(&observed);assert(observed.serial==serial); /* read does not consume */
    assert(!method(mouse,9,2,args));assert(!MEM32(out) && !MEM32(out+4));
    gp_input_last_mouse(&observed);assert(observed.serial==serial+1 && !observed.x && !observed.y);
    args[0]=256;assert(!method(keyboard,9,2,args));assert(MEM8(out+0x9d)==0x80 && !MEM8(out+0x1d));
    uint32_t count=out+400;MEM32(count)=4;args[0]=16;args[1]=out;args[2]=count;args[3]=1;
    assert(!method(keyboard,10,4,args));assert(MEM32(count)==1 && MEM32(out)==0x9d && MEM32(out+4)==0x80);
    assert((uint32_t)(hle_ticks_ms()-MEM32(out+8))<1000); /* guest clock, not SDL uptime */
    uint32_t seq=MEM32(out+12);assert(seq);
    push_key(SDL_KEYDOWN,SDL_SCANCODE_RCTRL); /* OS repeat is not another edge */
    MEM32(count)=4;assert(!method(keyboard,10,4,args));assert(MEM32(count)==1 && MEM32(out+12)==seq);
    MEM32(count)=4;args[3]=0;assert(!method(keyboard,10,4,args));assert(MEM32(count)==1);
    MEM32(count)=4;assert(!method(keyboard,10,4,args));assert(!MEM32(count));
    assert(!method(mouse,8,0,args));args[0]=16;args[1]=out;assert(method(mouse,9,2,args)==0x8007000cu);
    assert(!method(mouse,7,0,args));
    /* Reacquiring snapshots held buttons, and starts with no old events. */
    assert(!method(keyboard,8,0,args));
    assert(!method(keyboard,7,0,args));args[0]=256;args[1]=out;
    assert(!method(keyboard,9,2,args) && MEM8(out+0x9d)==0x80);
    assert(!method(keyboard,8,0,args));push_key(SDL_KEYUP,SDL_SCANCODE_RCTRL);
    push_key(SDL_KEYDOWN,SDL_SCANCODE_W);
    assert(!method(keyboard,7,0,args));args[0]=256;args[1]=out;
    assert(!method(keyboard,9,2,args) && MEM8(out+17)==0x80 && !MEM8(out+0x9d));
    MEM32(count)=0xffffffffu;args[0]=16;args[1]=0;args[2]=count;args[3]=1;
    assert(!method(keyboard,10,4,args) && MEM32(count)==0);
    assert(!method(mouse,8,0,args));
    SDL_zero(e);e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_RIGHT;assert(SDL_PushEvent(&e)==1);
    assert(!method(mouse,7,0,args));args[0]=16;args[1]=out;
    assert(!method(mouse,9,2,args) && MEM8(out+13)==0x80 && !MEM32(out));
    SDL_zero(e);e.type=SDL_MOUSEBUTTONUP;e.button.button=SDL_BUTTON_RIGHT;assert(SDL_PushEvent(&e)==1);
    /* Modal native controls consume queued presses but preserve held state. */
    push_key(SDL_KEYUP,SDL_SCANCODE_W);
    push_key(SDL_KEYDOWN,SDL_SCANCODE_ESCAPE);
    gp_input_discard_menu_events();
    MEM32(count)=100;args[0]=16;args[1]=out;args[2]=count;args[3]=0;
    assert(!method(keyboard,10,4,args) && MEM32(count)==0);
    args[0]=256;args[1]=out;
    assert(!method(keyboard,9,2,args) && MEM8(out+1)==0x80);
    push_key(SDL_KEYUP,SDL_SCANCODE_ESCAPE);
    gp_input_discard_menu_events();
    /* Overflow is reported, and count remains bounded. */
    for(int i=0;i<7;i++){SDL_zero(e);e.type=SDL_MOUSEMOTION;e.motion.xrel=1;assert(SDL_PushEvent(&e)==1);}
    MEM32(count)=100;args[0]=16;args[1]=out;args[2]=count;args[3]=0;
    args[3]=1;assert(method(mouse,10,4,args)==1 && MEM32(count)==4);
    MEM32(count)=0xffffffffu;args[1]=0;assert(method(mouse,10,4,args)==1 && MEM32(count)==4);
    MEM32(count)=0xffffffffu;args[3]=0;assert(method(mouse,10,4,args)==1 && MEM32(count)==4);
    MEM32(count)=0xffffffffu;assert(!method(mouse,10,4,args) && MEM32(count)==0);
    /* Foreground loss is different from explicit Unacquire. Reacquire must
     * fail while another app still has focus, then recover on focus gain. */
    uint32_t cls=hle_va(hle_alloc(16));strcpy(hle_ptr(cls),"#32770");
    uint32_t wa[]={0,cls,0,0x10000000,0,0,640,480,0,0,0,0};
    uint32_t hwnd=hle_call_guest(hle_resolve("CreateWindowExA"),12,wa);assert(hwnd);
    assert(!method(keyboard,8,0,args));args[0]=hwnd;args[1]=6;
    assert(!method(keyboard,13,2,args));assert(!method(keyboard,7,0,args));
    push_focus(SDL_WINDOWEVENT_FOCUS_LOST);args[0]=256;args[1]=out;
    assert(method(keyboard,9,2,args)==0x8007001eu);
    assert(method(keyboard,7,0,args)==0x80070005u);
    push_focus(SDL_WINDOWEVENT_FOCUS_GAINED);assert(!method(keyboard,7,0,args));
    assert(!method(keyboard,9,2,args) && !MEM8(out+17));
    assert(method(keyboard,7,0,args)==1); /* Acquire is not reference counted. */
    assert(!method(keyboard,8,0,args));assert(method(keyboard,9,2,args)==0x8007000cu);
    args[0]=0xdeadbeef;args[1]=6;assert(method(keyboard,13,2,args)==0x80070006u);
    args[0]=hwnd;args[1]=9;assert(method(keyboard,13,2,args)==0x80004001u);
    const char *capture_test=getenv("GP_TEST_INPUT_CAPTURE");
    if(capture_test) {
        /* Opt in on a private display with the expected backend capability. */
        SDL_bool captured=strcmp(capture_test,"unavailable")?SDL_TRUE:SDL_FALSE;
        assert(!SDL_InitSubSystem(SDL_INIT_VIDEO));
        SDL_Window *window=SDL_CreateWindow("Native input capture test",0,0,320,200,SDL_WINDOW_SHOWN);
        assert(window);SDL_RaiseWindow(window);SDL_PumpEvents();
        push_focus(SDL_WINDOWEVENT_FOCUS_GAINED);
        assert(!method(mouse,8,0,args));args[0]=hwnd;args[1]=6;
        assert(!method(mouse,13,2,args));assert(!method(mouse,7,0,args));
        assert(SDL_GetRelativeMouseMode()==SDL_FALSE);
        uint32_t show[]={0};hle_call_guest(hle_resolve("ShowCursor"),1,show);
        args[0]=16;args[1]=out;assert(!method(mouse,9,2,args));
        assert(SDL_GetRelativeMouseMode()==captured);
        gp_input_menu_pointer(1);assert(SDL_GetRelativeMouseMode()==captured);
        SDL_zero(e);e.type=SDL_MOUSEMOTION;e.motion.xrel=12;e.motion.yrel=-9;assert(SDL_PushEvent(&e)==1);
        gp_input_discard_menu_events(); /* UI consumption must retain pending DI motion. */
        assert(!method(mouse,9,2,args));assert(MEM32(out)==12&&(int32_t)MEM32(out+4)==-9);
        gp_input_menu_pointer(0);assert(SDL_GetRelativeMouseMode()==captured);
        gp_input_capture_flight(0);assert(SDL_GetRelativeMouseMode()==SDL_FALSE);
        assert(!method(mouse,9,2,args));assert(SDL_GetRelativeMouseMode()==SDL_FALSE);
        gp_input_capture_flight(1);assert(SDL_GetRelativeMouseMode()==captured);
        show[0]=1;hle_call_guest(hle_resolve("ShowCursor"),1,show);
        assert(!method(mouse,9,2,args));assert(SDL_GetRelativeMouseMode()==SDL_FALSE);
        assert(!method(mouse,8,0,args));args[0]=hwnd;args[1]=5;
        assert(!method(mouse,13,2,args));assert(!method(mouse,7,0,args));
        assert(SDL_GetRelativeMouseMode()==captured);
        gp_input_capture_flight(0);assert(SDL_GetRelativeMouseMode()==captured);
        push_focus(SDL_WINDOWEVENT_FOCUS_LOST);args[0]=16;args[1]=out;
        assert(method(mouse,9,2,args)==0x8007001eu);
        assert(SDL_GetRelativeMouseMode()==SDL_FALSE);
        push_focus(SDL_WINDOWEVENT_FOCUS_GAINED);assert(!method(mouse,7,0,args));
        assert(SDL_GetRelativeMouseMode()==captured);
        assert(!method(mouse,8,0,args));assert(SDL_GetRelativeMouseMode()==SDL_FALSE);
        SDL_DestroyWindow(window);
        printf("Private mouse %s: motion, hidden and exclusive capture requests, focus loss, reacquire and Unacquire passed\n",
               captured?"capture":"fallback");
    }
    /* SDL's virtual controller exercises the real GameController API without
     * borrowing a physical device or changing the user's input profile. */
    GPConfig config;gp_config_defaults(&config);char error[256];
    assert(!gp_config_set(&config,"Controller","Enabled","true",error,sizeof error));
    assert(!gp_config_set(&config,"Controller","Profile","custom",error,sizeof error));
    assert(!gp_config_set(&config,"ControllerBindings","Fire","y",error,sizeof error));
    assert(!gp_config_set(&config,"ControllerBindings","WeaponSelectDown","leftstick",error,sizeof error));
    assert(!gp_config_set(&config,"ControllerBindings","ChangeView","none",error,sizeof error));
    /* SDL's basic virtual controller has USB identity 0000:0000. Limit
     * enumeration in this test process before initializing the subsystem. */
    assert(SDL_SetHintWithPriority(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT,
                                   "0x0000/0x0000",SDL_HINT_OVERRIDE));
    gp_input_controller_configure(&config);
    int index=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,6,15,0);
    assert(index>=0 && SDL_IsGameController(index));
    SDL_Joystick *virtual=SDL_JoystickOpen(index);assert(virtual);
    push_focus(SDL_WINDOWEVENT_FOCUS_GAINED);
    assert(!SDL_JoystickSetVirtualButton(virtual,SDL_CONTROLLER_BUTTON_A,1));
    SDL_GameControllerUpdate();
    args[0]=hwnd;args[1]=6;assert(!method(keyboard,13,2,args));
    assert(!method(keyboard,7,0,args));args[0]=256;args[1]=out;
    assert(!method(keyboard,9,2,args) && MEM8(out+28)==0x80); /* menu confirm */
    assert(!gp_input_controller_actions(0,0));
    assert(!SDL_JoystickSetVirtualButton(virtual,SDL_CONTROLLER_BUTTON_A,0));
    assert(!SDL_JoystickSetVirtualButton(virtual,SDL_CONTROLLER_BUTTON_Y,1));
    assert(!SDL_JoystickSetVirtualButton(virtual,SDL_CONTROLLER_BUTTON_B,1));
    assert(!SDL_JoystickSetVirtualButton(virtual,SDL_CONTROLLER_BUTTON_LEFTSTICK,1));
    SDL_GameControllerUpdate();
    unsigned pad_first=gp_input_controller_actions(1,0);
    assert(pad_first==(0x10|0x80|0x10000)); /* Fire, unbound Scan/Previous */
    assert(gp_input_controller_actions(1,0)==0x10); /* Scan/Previous are edges */
    assert(!SDL_JoystickSetVirtualAxis(virtual,SDL_CONTROLLER_AXIS_LEFTX,32767));
    SDL_GameControllerUpdate();
    /* The optional X11 branch explicitly released the mouse before closing its window. */
    assert(method(mouse,8,0,args)==(capture_test?1u:0u));
    args[0]=hwnd;args[1]=6;
    assert(!method(mouse,13,2,args));assert(!method(mouse,7,0,args));
    args[0]=16;args[1]=out;assert(!method(mouse,9,2,args));
    SDL_Delay(25);assert(!method(mouse,9,2,args));assert((int32_t)MEM32(out)>0);
    push_focus(SDL_WINDOWEVENT_FOCUS_LOST);
    assert(!gp_input_controller_actions(1,0));
    assert(method(keyboard,9,2,(uint32_t[]){256,out})==0x8007001eu);
    push_focus(SDL_WINDOWEVENT_FOCUS_GAINED);
    assert(!method(keyboard,7,0,args));
    assert(!method(keyboard,9,2,(uint32_t[]){256,out}));
    assert(!MEM8(out+28));
    assert(!SDL_JoystickDetachVirtual(index));
    SDL_JoystickClose(virtual);
    assert(!gp_input_controller_actions(1,0));
    assert(!gp_config_set(&config,"Controller","Profile","weapons-of-justice",error,sizeof error));
    assert(!gp_config_set(&config,"Controller","InvertPitch","false",error,sizeof error));
    gp_input_controller_configure(&config);
    check_woj_pad(keyboard,out,0,0,0);
    check_woj_pad(keyboard,out,1,0,0);
    assert(!gp_config_set(&config,"Controller","Profile","weapons-of-justice-analog2",error,sizeof error));
    gp_input_controller_configure(&config);
    check_woj_pad(keyboard,out,1,1,0);
    assert(!gp_config_set(&config,"Controller","InvertPitch","true",error,sizeof error));
    gp_input_controller_configure(&config);
    check_woj_pad(keyboard,out,1,1,1);
    assert(!gp_config_set(&config,"Controller","Profile","modern",error,sizeof error));
    gp_input_controller_configure(&config);
    check_modern_pad(keyboard,out,0);
    check_modern_pad(keyboard,out,1);
    check_binding_devices(mouse,out);
    puts("WOJ controller: standard and reordered SDL mappings, menu/flight, held and edge actions, triggers, focus and hotplug passed");
    assert(method(mouse,8,0,args)==1);assert(!method(keyboard,8,0,args));
    check_rumble(1);check_rumble(0);
    puts("Mapped and raw SDL vibration: both motors, input ownership, focus and Off passed");
    assert(!method(mouse,2,0,args));assert(!method(keyboard,2,0,args));assert(!method(di,2,0,args));
    puts("Input regression: enumeration callbacks/filters, state/events, timestamps, reacquire, focus loss, peek/flush and overflow passed");
    SDL_Quit();return 0;
}
