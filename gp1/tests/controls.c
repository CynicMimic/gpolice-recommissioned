#define _GNU_SOURCE
#include "host.h"
#include "win32hle.h"
#include "../src/controls.h"
#include "../src/input_host.h"
#include "../src/controller_weapons.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
static struct gp_input_sample input;
static int capture_policy;
static unsigned pulses, stops, motor, duration;
static int force_live;
void gp_input_force_flight(int live){force_live=live;}
void gp_input_controller_rumble(uint16_t strength,unsigned milliseconds) {
    motor=strength;duration=milliseconds;
    if(strength)++pulses;else ++stops;
}
void gp_input_capture_flight(int enabled){capture_policy=enabled;}
static uint8_t keys[256];static unsigned buttons,generation=1;static int focused=1;
void gp_input_debug_keys(uint8_t keys[256],int menu){(void)keys;(void)menu;}
void gp_input_snapshot(uint8_t out[256],unsigned *b,int *f,unsigned *g){memcpy(out,keys,256);*b=buttons;*f=focused;*g=generation;}
void gp_input_last_mouse(struct gp_input_sample *out){*out=input;}
void gp_input_controller_look(int *yaw,int *pitch){*yaw=*pitch=0;}
uint32_t gp_input_controller_actions(int flight,int skip){(void)flight;(void)skip;return 0;}
static unsigned frame(int x,int y,unsigned b,int wheel,unsigned keymask,unsigned error) {
    input=(struct gp_input_sample){x,y,wheel,b,1,generation,input.serial+1};buttons=b;
    gp_controls_poll(error);MEM32(0x530000)=keymask;gp_controls_apply(0x530000);return MEM32(0x530000);
}
static void check_feedback(void) {
    const uint32_t player=0x510000;
    MEM32(0x531314)=player;
    MEM32(player+0x1f3)=100;
    frame(0,0,0,0,0,0);
    ++MEM32(player+0x1c7); /* Support request, no discharge. */
    frame(0,0,0,0,0x10,0);
    assert(!pulses && !stops && force_live);
    ++MEM32(player+0x19f);
    frame(0,0,0,0,0,0);
    assert(pulses==1 && motor==14000 && duration==45);
    frame(0,0,0,0,0,0);
    assert(pulses==1 && !stops); /* Let the pulse expire on the pad. */
    for(unsigned i=0;i<6;i++) {
        ++MEM32(player+0x1af+4*i);++MEM32(player+0x19f);
        frame(0,0,0,0,0,0);
        assert(pulses==i+2 && motor==30000 && duration==100);
    }
    --MEM32(player+0x1f3);++MEM32(player+0x1af);++MEM32(player+0x19f);
    frame(0,0,0,0,0,0);
    assert(pulses==8 && motor==50000 && duration==150);
    MEM32(0x532494)=1;
    frame(0,0,0,0,0,0);
    assert(stops==1 && !motor && !force_live);
    --MEM32(player+0x1f3);MEM32(0x532494)=0;
    frame(0,0,0,0,0,0);
    ++generation;--MEM32(player+0x1f3);
    frame(0,0,0,0,0,0);
    MEM32(0x531314)=player+0x800;
    frame(0,0,0,0,0,0);
    assert(pulses==8);
    MEM32(0x531314)=0;
    gp_controls_menu();
    puts("Primary, six secondary clocks, hull priority, idle, pause and player replacement feedback passed");
}
int main(void) {
    recomp_host_init();assert(hle_vm_reserve(0x400000,0x140000)==0x400000);
    /* Mission 4 carries the cannon (0) and secondaries 1 and 5. Model the
     * original weapon consumer changing selection between input samples. */
    MEM32(0x531274)=99;MEM32(0x531278)=15;MEM32(0x531288)=20;
    uint32_t pad=GP_PAD_WOJ_ACTIVE;
    assert(gp_woj_weapon_actions(pad|GP_PAD_SECONDARY_FIRE,1)==0x10000);
    assert(!gp_woj_weapon_actions(pad,1)); /* release before OEM consumes tap */
    MEM8(0x531322)=1;
    assert(gp_woj_weapon_actions(pad,1)==0x10);
    assert(!gp_woj_weapon_actions(pad,1));
    assert(gp_woj_weapon_actions(pad|GP_PAD_CYCLE_SECONDARY,1)==0x10000);
    MEM8(0x531322)=5;
    assert(!gp_woj_weapon_actions(pad,1)); /* cycle alone never fires */
    assert(gp_woj_weapon_actions(pad|GP_PAD_PREV_SECONDARY,1)==0x8000);
    MEM8(0x531322)=1;
    assert(!gp_woj_weapon_actions(pad,1));
    assert(gp_woj_weapon_actions(pad|GP_PAD_CYCLE_SECONDARY,1)==0x10000);
    MEM8(0x531322)=5;
    assert(!gp_woj_weapon_actions(pad,1));
    assert(gp_woj_weapon_actions(pad|GP_PAD_PRIMARY_FIRE,1)==0x10000);
    MEM8(0x531322)=0;
    assert(gp_woj_weapon_actions(pad|GP_PAD_PRIMARY_FIRE,1)==0x10);
    assert(gp_woj_weapon_actions(pad|GP_PAD_SECONDARY_FIRE,1)==0x8000);
    assert(!gp_woj_weapon_actions(0,1)); /* detached before selector changed */
    MEM8(0x531322)=5;
    assert(!gp_woj_weapon_actions(pad,1));
    assert(gp_woj_weapon_actions(pad|GP_PAD_PRIMARY_FIRE|GP_PAD_SECONDARY_FIRE,1)==0x10);
    MEM8(0x531322)=0;MEM32(0x531278)=0;MEM32(0x531288)=0;
    assert(!gp_woj_weapon_actions(pad|GP_PAD_SECONDARY_FIRE,1)); /* no secondary */
    assert(!gp_woj_weapon_actions(pad|GP_PAD_CYCLE_SECONDARY,1));
    assert(!gp_woj_weapon_actions(0,0));
    char path[]="/tmp/gp-controls-test-XXXXXX";assert(mkdtemp(path));char file[256];snprintf(file,sizeof file,"%s/.native-controls.ini",path);
    FILE *f=fopen(file,"w");assert(f);fputs("Version=1\nEnabled=1\nInvertY=0\nButtons=1\nSensitivityX=100\nSensitivityY=100\nButton4=1\nButton8=2\nButton12=9\nButton13=10\n",f);fclose(f);gp_controls_init(path);unlink(file);rmdir(path);
    MEM32(0x5324b8)=0xe0;MEM32(0x5324ac)=1;
    gp_controls_menu();
    check_feedback();
    frame(100,100,1,0,0,0);assert(!MEM16(0x5095b4)&&!MEM16(0x5095b6)); /* Initial sample/menu hold discarded. */
    assert(!frame(0,0,1,0,0,0));frame(0,0,0,0,0,0);assert(frame(0,0,1,0,0,0)&0x10);
    frame(0,0,0,0,0,0);MEM16(0x5095b4)=0;
    for(int i=0;i<2400;i++)frame(1,0,0,0,0,0);
    assert(MEM16(0x5095b4)==0); /* Exact full turn, no desktop edge bound. */
    for(int i=0;i<100;i++)frame(1,0,0,0,0,0);
    unsigned fine=MEM16(0x5095b4);gp_controls_menu();frame(0,0,0,0,0,0);MEM16(0x5095b4)=0;
    frame(100,0,0,0,0,0);assert(MEM16(0x5095b4)==fine);
    unsigned angle=MEM16(0x5095b4);frame(100,100,0,0,0x1401,0);assert(MEM16(0x5095b4)==angle&&!MEM16(0x5095b6));
    frame(0,3000,0,0,0,0);assert((int16_t)MEM16(0x5095b6)==16000);frame(0,-1,0,0,0,0);assert((int16_t)MEM16(0x5095b6)<16000);
    frame(0,-3000,0,0,0,0);assert((int16_t)MEM16(0x5095b6)==-16000);
    MEM32(0x532494)=1;angle=MEM16(0x5095b4);assert(!frame(200,0,1,120,0,0));assert(MEM16(0x5095b4)==angle);
    assert(gp_controls_pause_key(0xd0,0)==0xc8);assert(gp_controls_pause_key(0xc8,1)==0xd0);
    MEM32(0x5324b8)=0xe1;assert(gp_controls_pause_key(42,0)==42);MEM32(0x5324b8)=0xe0;
    MEM32(0x532494)=0;assert(gp_controls_pause_key(42,1)==42);MEM32(0x532494)=1;
    MEM32(0x532494)=0;assert(!frame(200,0,1,120,0,0));assert(!frame(0,0,1,0,0,0));
    frame(0,0,0,0,0,0);assert(frame(0,0,2,0,0,0)==0x80);
    focused=0;++generation;assert(!frame(200,0,1,120,0,0));focused=1;++generation;
    assert(!frame(200,0,1,120,0,0));assert(MEM16(0x5095b4)==angle);
    frame(0,0,0,0,0,0);assert(frame(0,0,0,120,0,0)==0x8000);assert(!frame(0,0,0,120,0,0));assert(!frame(0,0,0,0,0,0));
    assert(!frame(100,0,1,0,0,0x8007001e));assert(MEM16(0x5095b4)==angle);
    assert(!frame(100,0,1,0,0,0));frame(0,0,0,0,0,0);assert(frame(0,0,1,0,0,0)&0x10);
    MEM32(0x5324ac)=0x201;gp_controls_menu();assert(!frame(100,100,0,0,0,0));
    assert(frame(100,100,3,120,0,0)==0x10);assert(MEM16(0x5095b4)==angle); /* Cinematic accepts Fire only. */
    MEM32(0x5324ac)=0x21;assert(!frame(100,100,3,120,0,0));
    uint32_t table=hle_va(hle_alloc(119*5)),token=hle_guest_strdup("KEY_NONE\r\n");MEM32(0x504d40)=table;
    assert(gp_controls_decode_none(token,table,119));assert(!gp_controls_decode_none(token,table+5,119));
    assert(!gp_controls_decode_none(hle_guest_strdup("KEY_NONE_EXTRA"),table,119));
    uint32_t encoded=gp_controls_encode_none(123,255,table+119*5,119);assert(!strcmp(hle_ptr(encoded)," KEY_NONE\n"));
    assert(gp_controls_encode_none(123,254,table+119*5,119)==123);
    /* A hand-edited native INI must change the live control path, not only
     * parse successfully. Imported keyboard/CFG remains untouched. */
    GPConfig config;char config_error[256];gp_config_defaults(&config);
    char native_path[]="/tmp/gp-controls-ini-XXXXXX";int fd=mkstemp(native_path);assert(fd>=0);
    f=fdopen(fd,"w");assert(f);
    fputs("[Native]\nConfigVersion=1\n[Mouse]\nSensitivityX=200\nSensitivityY=50\nInvertY=true\n[MouseBindings]\nFire=4\n[Strafe]\nEnabled=false\n",f);fclose(f);
    assert(!gp_config_read(&config,native_path,config_error,sizeof config_error));unlink(native_path);
    MEM32(0x504d40)=0;MEM32(0x5324ac)=1;gp_controls_configure(&config);assert(capture_policy);
    MEM16(0x5095b4)=MEM16(0x5095b6)=0;
    frame(0,0,0,0,0,0);frame(100,100,0,0,0,0);
    assert(MEM16(0x5095b4)==5461);assert((int16_t)MEM16(0x5095b6)==-1365);
    assert(!(frame(0,0,1,0,0,0)&0x10));frame(0,0,0,0,0,0);
    assert(frame(0,0,8,0,0,0)&0x10);
    puts("Native mouse displacement, pitch limits, keyboard precedence, focus/pause, held-input, cutscene, wheel and unbound codec passed");
}

void gp_native_shadow_debug_suspend(void){}
void gp_native_shadow_debug_input(int down,int active,unsigned generation){(void)down;(void)active;(void)generation;}
