#include "host.h"
#include "win32hle.h"
#include "../src/debug_tools.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
static uint8_t keys[256];static int focused=1;static unsigned generation=1;
void gp_input_debug_keys(uint8_t keys[256],int menu){(void)keys;(void)menu;}
void gp_input_snapshot(uint8_t out[256],unsigned *b,int *f,unsigned *g){assert(*b==0);memcpy(out,keys,256);*f=focused;*g=generation;}
static unsigned discarded;
void gp_input_discard_menu_events(void){discarded++;}
static int (*update)(void);
extern int demo_test_mode;
static void idle(void){memset(keys,0,256);update();}
static void tap(unsigned key){keys[key]=0x80;update();keys[key]=0;update();}
enum { WEAPONS_KEY=0x30, LEVELS_KEY=0x26 };
int main(void){
    recomp_host_init();assert(hle_vm_reserve(0x400000,0x140000)==0x400000);
    MEM32(0x532494)=1;MEM32(0x531314)=0x510000;
    for(unsigned i=0;i<17;i++)MEM32(0x531274+4*i)=i==10?2:20;
    MEM32(0x531274)=99;MEM32(0x531278)=(uint32_t)-1;
    update=gp_debug_tools_pause;idle();tap(0x3f);assert(!gp_debug_tools_page());
    tap(WEAPONS_KEY);assert(gp_debug_tools_page()==1);
    MEM8(0x53bd09)=3;MEM32(0x5052fc)=1;tap(0xcd);
    assert(discarded&&!MEM8(0x53bd09)&&MEM32(0x5052fc)==1);
    assert(gp_debug_tools_value(1)==0&&MEM32(0x531278)==(uint32_t)-1);
    tap(0xcd);
    assert(gp_debug_tools_value(1)==1);tap(1);assert(!gp_debug_tools_page()&&MEM32(0x531278)==(uint32_t)-1);
    idle();tap(WEAPONS_KEY);tap(0xcd);tap(0xcd);tap(0x1c);assert(!gp_debug_tools_page()&&MEM32(0x531278)==1);
    idle();tap(WEAPONS_KEY);tap(0xc8);assert(gp_debug_tools_row()==0);tap(0xcb);
    assert(gp_debug_tools_value(0)==99);
    for(unsigned i=0;i<10;i++)tap(0xd0);
    assert(gp_debug_tools_row()==10);for(unsigned i=0;i<10;i++)tap(0xcd);
    assert(gp_debug_tools_value(10)==3);
    for(unsigned i=0;i<10;i++)tap(0xcb);
    assert(gp_debug_tools_value(10)==0);
    tap(0xd0);keys[0x2a]=0x80;tap(0xcd);
    assert(gp_debug_tools_value(11)==25);keys[0x2a]=0;
    for(unsigned i=0;i<110;i++)tap(0xcd);
    assert(gp_debug_tools_value(11)==99);
    MEM32(0x531274+4*11)=77;tap(0x1c);assert(!gp_debug_tools_page()&&MEM32(0x531274+4*11)==77); /* conflict is atomic */
    MEM32(0x50535c)=1;update=gp_debug_tools_frontend;idle();MEM32(0x509e88)=3;MEM8(0x50506f)=3;MEM32(0x531a0c)=0;
    MEM32(0x5052c8)=2;MEM32(0x506fec)=7;MEM32(0x506ff0)=42;
    tap(0x40);assert(!gp_debug_tools_page());tap(LEVELS_KEY);assert(gp_debug_tools_page()==2);
    for(unsigned i=0;i<300;i++)tap(0xc9);
    assert(gp_debug_tools_row()==0&&MEM8(0x50506f)==3);
    for(unsigned i=0;i<300;i++)tap(0xd1);
    assert(gp_debug_tools_row()==45&&gp_debug_tools_level_id(45)==47&&MEM8(0x50506f)==3);
    tap(0xc7);tap(0xd0);tap(0x1c);
    assert(gp_debug_tools_preview()&&MEM32(0x509e88)==3&&MEM8(0x50506f)==3&&MEM32(0x531a0c)==0);
    idle();tap(LEVELS_KEY);tap(0x0e);assert(!gp_debug_tools_preview()&&MEM32(0x509e88)==3&&!MEM32(0x531a0c));
    assert(MEM32(0x5052c8)==2&&MEM32(0x506fec)==7&&MEM32(0x506ff0)==42);
    idle();tap(LEVELS_KEY);tap(0x1c);gp_debug_tools_frontend_action(0);assert(gp_debug_tools_preview());
    gp_debug_tools_frontend_action(1);assert(!gp_debug_tools_preview()&&MEM32(0x509e88)==3);
    /* Campaign selection commits both original IDs, relinquishes temporary
     * ownership, and clears only the mission-selection cheat guard. */
    for(unsigned id=1;id<=35;id++){
        idle();tap(LEVELS_KEY);tap(0xc7);for(unsigned i=1;i<id;i++)tap(0xd0);tap(0x1c);
        MEM32(0x531a0c)=7;gp_debug_tools_prepare_mission();
        assert(MEM32(0x5052c8)==2&&MEM8(0x509e88)==id&&MEM8(0x50506f)==id);
        assert(!MEM32(0x531a0c)&&!gp_debug_tools_preview());
        gp_debug_tools_mission_start();gp_debug_tools_level_selection_configure(0);
        /* Original result/save/load may advance or restore these IDs. The
         * disabled selector must neither rewrite nor own them. */
        MEM8(0x509e88)=MEM8(0x50506f)=(uint8_t)(id+1);idle();tap(LEVELS_KEY);
        assert(!gp_debug_tools_page()&&MEM8(0x509e88)==id+1&&MEM8(0x50506f)==id+1);
        assert(!MEM32(0x531a0c));gp_debug_tools_level_selection_configure(1);
    }
    idle();focused=0;keys[LEVELS_KEY]=0x80;update();focused=1;generation++;update();
    assert(!gp_debug_tools_page());
    idle();tap(LEVELS_KEY);assert(gp_debug_tools_page()==2);keys[0xd0]=0x80;update();unsigned row=gp_debug_tools_row();
    for(unsigned i=0;i<100;i++)update();
    assert(gp_debug_tools_row()==row);idle();tap(1);
    for(unsigned i=0;i<46;i++)assert(gp_debug_tools_level_id(i)!=36&&gp_debug_tools_level_id(i)<=47);
    assert(!gp_debug_tools_level_id(46));
    idle();MEM8(0x509e89)=0xa5;tap(LEVELS_KEY);tap(0x1c);assert(MEM8(0x509e89)==0xa5);
    gp_debug_tools_frontend_action(1);assert(MEM8(0x509e89)==0xa5);
    /* Every special mission stays pending until New Mission, keeps adjacent
     * byte state, and restores a pre-existing campaign/cheat state on return. */
    for(unsigned r=35;r<46;r++){
        idle();MEM8(0x509e88)=9;MEM8(0x50506f)=9;MEM32(0x531a0c)=7;
        tap(LEVELS_KEY);tap(0xcf);for(unsigned i=r;i<45;i++)tap(0xc8);tap(0x1c);
        assert(gp_debug_tools_selected_level()==r+2&&MEM8(0x509e88)==9&&MEM32(0x531a0c)==7);
        gp_debug_tools_prepare_mission();assert(MEM8(0x509e88)==r+2&&MEM32(0x5052c8)==2&&MEM32(0x531a0c)==1);
        gp_debug_tools_mission_start();MEM8(0x509e88)--;idle();
        assert(MEM8(0x509e88)==9&&MEM8(0x50506f)==9&&MEM32(0x531a0c)==7&&MEM8(0x509e89)==0xa5);
    }
    idle();tap(LEVELS_KEY);tap(0x1c);MEM32(0x5052c8)=0;gp_debug_tools_frontend_action(1);
    assert(MEM32(0x5052c8)==0); /* Pending cancellation has no original writes. */
    /* Demo UI owns Enter/Escape until release and never leaks a cancelled
     * restart into the underlying pause menu. Lifecycle is tested separately. */
    gp_debug_tools_reset();update=gp_debug_tools_pause;MEM32(0x532494)=1;idle();
    tap(0x13);assert(!gp_debug_tools_page());
    idle();tap(0x13);assert(!gp_debug_tools_page());
    idle();tap(0x19);assert(gp_debug_tools_page()==3);tap(0x1c);assert(gp_debug_tools_page()==3);
    tap(1);assert(!gp_debug_tools_page());
    idle();demo_test_mode=1;tap(WEAPONS_KEY);tap(0x19);assert(!gp_debug_tools_page());
    keys[1]=0x80;assert(update()==0); /* Recording pause still lets OEM Resume/Quit work. */
    keys[1]=0;demo_test_mode=0;idle();
    puts("Debug tools: transactional ammo, bounds, special preservation, focus/held input, selector ranges and campaign restoration passed");
}
