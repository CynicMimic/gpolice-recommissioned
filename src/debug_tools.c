#include "win32hle.h"
#include "input_host.h"
#include "bindings.h"
#include "debug_tools.h"
#include "demo_tools.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* DirectInput physical scans: B for bullets, L for levels. Both are unused
 * by the checked live keyboard profile and original saved keyboard controls. */
enum { WEAPONS_KEY=0x30, LEVELS_KEY=0x26, PLAY_KEY=0x19, RECORD_KEY=0x13 };
static int level_selection_enabled=1;
void gp_debug_tools_level_selection_configure(int enabled){level_selection_enabled=!!enabled;}
int gp_debug_tools_level_selection_enabled(void){return level_selection_enabled;}

/* Native state is separate from the OEM's overlapping pause/submenu indexes. */
static struct {
    int page,release,seen,focused,preview,prepared,launched;
    unsigned row,generation,front_time,pending_id;
    int front_seen;
    uint8_t previous[256];
    int32_t ammo[17],original[17];
    uint32_t cheat,front_status,notice_type,notice_time;
    uint8_t selection,continuation;
} s;
static const char *const names[]={"CANNON","MIS-IR","MIS-HYP","MIS-FIRE","MIS-STAR",
    "ROCKETS","BOMBLETS","FOAM","BMB-1000","BMB-500","BEACON","PLASMA","LASER","EPP",
    "WINGMEN","DROPBOMB","SUPPLIES"};
static void event(const char *name){
    fprintf(stderr,"[debug-tools] %s page=%d row=%u mission=%u continuation=%u guard=%u target=%u\n",
        name,s.page,s.row,MEM8(0x509e88),MEM8(0x50506f),MEM32(0x531a0c),s.pending_id);
}
void gp_debug_tools_reset(void){memset(&s,0,sizeof s);}
int gp_debug_tools_page(void){return s.page;}
unsigned gp_debug_tools_row(void){return s.row;}
int gp_debug_tools_value(unsigned row){return row<17?s.ammo[row]:0;}
int gp_debug_tools_preview(void){return s.preview;}
unsigned gp_debug_tools_selected_level(void){return s.preview?s.pending_id:0;}
int gp_debug_tools_frontend_visible(void){return s.front_seen&&(uint32_t)(hle_ticks_ms()-s.front_time)<250;}
const char *gp_debug_tools_weapon(unsigned row){return row<17?names[row]:"";}
unsigned gp_debug_tools_level_id(unsigned row){return row<35?row+1:row<46?row+2:0;}
static void restore_preview(void){
    if(!s.preview)return;
    if(s.prepared){
        if(!s.launched){
            MEM32(0x5052c8)=s.front_status;MEM32(0x506fec)=s.notice_type;MEM32(0x506ff0)=s.notice_time;
        }
        MEM8(0x509e88)=s.selection;MEM8(0x50506f)=s.continuation;MEM32(0x531a0c)=s.cheat;
    }
    s.preview=s.prepared=s.launched=0;event("campaign-restored");
}
void gp_debug_tools_frontend_action(unsigned row){
    /* Main menu row zero is New Mission. Restore before Load/Training/Options
     * or Quit so a later saved-game load owns its own progression state. */
    if(MEM32(0x50535c)==1&&row!=0)restore_preview();
}
void gp_debug_tools_prepare_mission(void){
    if(!s.preview)return;
    if(s.pending_id>=1&&s.pending_id<=35){
        /* Commit to the original campaign state. Its result/save/load code
         * now owns progression, even if this UI is subsequently disabled. */
        MEM8(0x509e88)=MEM8(0x50506f)=(uint8_t)s.pending_id;
        MEM32(0x5052c8)=2;MEM32(0x531a0c)=0;
        s.preview=s.prepared=s.launched=0;event("campaign-selected");return;
    }
    s.prepared=1;
    MEM8(0x509e88)=s.pending_id;
    MEM32(0x5052c8)=2;MEM32(0x531a0c)=1;
    event("preview-prepare");
}
void gp_debug_tools_mission_start(void){if(s.preview){s.launched=1;event("preview-start");}s.page=0;s.release=1;}
static int sample(uint8_t pressed[256],uint8_t held[256]){
    unsigned buttons=0,generation;int focus;
    gp_input_snapshot(held,&buttons,&focus,&generation);
    gp_input_debug_keys(held,1);
    memset(pressed,0,256);
    if(s.seen&&s.focused&&focus&&s.generation==generation)
        for(unsigned i=0;i<256;i++)pressed[i]=(held[i]&0x80)&&!(s.previous[i]&0x80);
    if(getenv("GP_DEBUG_TOOLS_TRACE")) {
        for(unsigned i=0;i<256;i++)if((held[i]&0x80)&&!(s.previous[i]&0x80))
            fprintf(stderr,"[debug-input] key=%u focus=%d release=%d page=%d generation=%u/%u buttons=%u\n",i,focus,s.release,s.page,generation,s.generation,buttons);
    }
    memcpy(s.previous,held,256);s.seen=1;s.focused=focus;s.generation=generation;
    /* Suppress all input through a focus boundary and until activation keys
     * and mouse buttons are released. The original menu cannot see Enter twice. */
    if(!focus){s.release=1;return 0;}
    if(s.release){
        int any=buttons!=0;for(unsigned i=0;i<256;i++)any|=!!(held[i]&0x80);
        if(!any)s.release=0;
        return 0;
    }
    return 1;
}
static int consume(void){
    gp_input_discard_menu_events();
    /* OEM 483530 builds held/edge bits here from buffered DI events. Clearing
     * only the host queue leaves a previously latched Escape/Enter behind. */
    memset(hle_ptr(0x53bd08),0,256);
    return 1;
}
static void close_page(const char *reason){s.page=0;s.release=1;event(reason);}
/* Page 3 is the native recordings browser. R operates directly in flight/pause. */
static int demo_page(const uint8_t p[256],int paused){
    if(p[1]||p[PLAY_KEY]||p[RECORD_KEY]){close_page("demo-cancel");return consume();}
    unsigned count=gp_demo_tools_count();
    if(s.row>=count)s.row=count?count-1:0;
    if(p[0xc8]&&s.row)s.row--;
    if(p[0xd0]&&s.row+1<count)s.row++;
    if(paused&&(p[0x1c]||p[0x9c])&&gp_demo_tools_play_start(s.row))close_page("demo-play");
    return consume();
}
int gp_debug_tools_pause(void){
    if(gp_demo_tools_mode()==2)return 1; /* Spectator owns C/Escape and transport. */
    if(!MEM32(0x532494)||!MEM32(0x531314)){s.page=0;return 0;}
    uint8_t p[256],held[256];int ready=sample(p,held);
    if(!ready)return consume();
    if(s.page>=3)return demo_page(p,1);
    if(!s.page){
        if(p[RECORD_KEY]){
            if(gp_demo_tools_mode()){gp_demo_tools_stop();s.release=1;}
            else{gp_demo_tools_record_start();s.release=1;}
            return consume();
        }
        if(gp_demo_tools_mode()&&(p[PLAY_KEY]||p[WEAPONS_KEY]))return consume();
        if(p[PLAY_KEY]){s.page=3;s.row=0;gp_demo_tools_refresh();return consume();}
        if(!p[WEAPONS_KEY])return 0; /* B is scoped to Pause, never flight. */
        for(unsigned i=0;i<17;i++)s.original[i]=s.ammo[i]=(int32_t)MEM32(0x531274+4*i);
        s.page=1;s.row=1;event("weapons-open");return consume();
    }
    if(p[1]||p[WEAPONS_KEY]){close_page("weapons-cancel");return consume();}
    if(p[0x1c]||p[0x9c]){
        /* The simulation is paused; refuse an unexpected external change. */
        for(unsigned i=0;i<17;i++)if((int32_t)MEM32(0x531274+4*i)!=s.original[i]){
            close_page("weapons-conflict");return consume();
        }
        for(unsigned i=1;i<17;i++)MEM32(0x531274+4*i)=(uint32_t)s.ammo[i];
        close_page("weapons-apply");return consume();
    }
    if(p[0xc8])s.row=s.row? s.row-1:16;
    if(p[0xd0])s.row=(s.row+1)%17;
    if(s.row&&(p[0xcb]||p[0xcd])){
        int step=(held[0x2a]|held[0x36])&0x80?5:1;
        int max=s.row==10?3:99;
        int64_t value=s.ammo[s.row];
        if(value<0)value=0;else value+=p[0xcd]?step:-step;
        if(value<0)value=0;
        if(value>max)value=max;
        s.ammo[s.row]=(int32_t)value;
    }
    return consume();
}
int gp_debug_tools_frontend(void){
    /* This callback runs only in the original main-menu input branch, after
     * result processing. Keep the cheat guard active throughout that processing. */
    gp_demo_tools_frontend();
    s.front_time=hle_ticks_ms();s.front_seen=MEM32(0x50535c)==1;
    if(s.launched)restore_preview();
    uint8_t p[256],held[256];int ready=sample(p,held);
    if(s.page||s.preview)MEM32(0x505624)=MEM32(0x52cf40); /* no idle demo takeover */
    if(!ready)return consume();
    if(s.page>=3)return demo_page(p,0);
    if(!s.page){
        if(s.front_seen&&p[PLAY_KEY]){s.page=3;s.row=0;gp_demo_tools_refresh();return consume();}
        if(!level_selection_enabled||!s.front_seen||!p[LEVELS_KEY])return 0;
        s.page=2;s.row=s.preview?(s.pending_id<=35?s.pending_id-1:s.pending_id-2):0;event("levels-open");return consume();
    }
    if(p[1]||p[LEVELS_KEY]){close_page("levels-cancel");return consume();}
    if(p[0x0e]){restore_preview();close_page("levels-campaign");return consume();}
    if(p[0xc8]||p[0xc9]){if(s.row)s.row--;}
    if(p[0xd0]||p[0xd1]){if(s.row<45)s.row++;}
    if(p[0xc7])s.row=0;
    if(p[0xcf])s.row=45;
    if(p[0xcb])s.row=s.row>9?s.row-10:0;
    if(p[0xcd])s.row=s.row<36?s.row+10:45;
    if(p[0x1c]||p[0x9c]){
        if(!s.preview){
            s.selection=MEM8(0x509e88);s.continuation=MEM8(0x50506f);s.cheat=MEM32(0x531a0c);
            s.front_status=MEM32(0x5052c8);s.notice_type=MEM32(0x506fec);s.notice_time=MEM32(0x506ff0);
        }
        s.preview=1;s.launched=0;
        /* Keep the original frontend on its current mission until the
         * New Mission transition. Special levels use the training load gate. */
        s.pending_id=gp_debug_tools_level_id(s.row);
        close_page("level-selected");
    }
    return consume();
}
