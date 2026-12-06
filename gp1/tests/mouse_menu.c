#define _POSIX_C_SOURCE 200809L
#include "host.h"
#include "win32hle.h"
#include "mouse_menu.h"
#include "mouse_menu_layout.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
static char path[4096],error[512];static GPConfig live;static unsigned applied;
static const unsigned layout[14]={0xd0,0xc8,0x1e,0x20,0x21,0x11,0x1f,0x2a,255,0x39,0x1d,0x2e,0x2f,255};
static void apply(const GPConfig *next,void *context){assert(context==&applied);live=*next;++applied;}
static void write_file(const char *text){FILE *f=fopen(path,"w");assert(f);assert(fputs(text,f)>=0);assert(!fclose(f));}
static char *read_file(void){FILE *f=fopen(path,"r");assert(f);fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);char *p=malloc(n+1);assert(p);assert(fread(p,1,n,f)==(size_t)n);p[n]=0;fclose(f);return p;}
static void set_float(float value){memcpy(hle_ptr(0x504fcf),&value,4);}
static float get_float(void){float value;memcpy(&value,hle_ptr(0x504fcf),4);return value;}
static void open_menu(void){
    uint32_t rectangles[12];memcpy(rectangles,hle_ptr(0x506314),sizeof rectangles);
    MEM32(0x506d48)=0xe0;gp_mouse_menu_controller_before();MEM32(0x506d48)=0xe1;
    memset(hle_ptr(0x50097c),0x33,56);gp_mouse_menu_controller_after();
    gp_mouse_menu_settings_before();assert(MEM32(0x506d48)==0xe1);
    assert(!gp_mouse_menu_pointer_activity(0,0,0));
    assert(gp_mouse_menu_pointer_activity(-1,0,0)&&gp_mouse_menu_pointer_activity(0,1,0)&&gp_mouse_menu_pointer_activity(0,0,1));
    assert(!memcmp(hle_ptr(0x506314),gp_mouse_bottom_rectangles,sizeof gp_mouse_bottom_rectangles));
    gp_mouse_menu_settings_after();assert(!memcmp(rectangles,hle_ptr(0x506314),sizeof rectangles));
    assert(MEM32(0x5324b8)==0xe0);
}
static void save_menu(int commit){gp_mouse_menu_settings_before();if(commit)gp_mouse_menu_commit();gp_mouse_menu_save();gp_mouse_menu_settings_after();assert(MEM32(0x506d48)==0xe0&&MEM32(0x5324b8)==0xe0);assert(!gp_mouse_menu_pointer_activity(1,1,1));}
static void key_state(unsigned fire){for(unsigned i=0;i<14;++i){unsigned want=i==4?fire:layout[i];assert(MEM32(0x50097c+i*4)==want&&MEM32(0x52cd80+i*4)==want);}}
static int setting(const char *s,const char *k){GPConfig c;assert(!gp_config_read(&c,path,error,sizeof error));return gp_config_int(&c,s,k);}
int main(void){
    gp_mouse_menu_native_pointer(1);
    assert(gp_mouse_menu_pointer_activity(1,0,0) && gp_mouse_menu_pointer_activity(0,0,1));
    assert(!gp_mouse_menu_pointer_activity(0,0,0));gp_mouse_menu_native_pointer(0);
    char directory[]="/tmp/gp-mouse-menu-XXXXXX";assert(mkdtemp(directory));snprintf(path,sizeof path,"%s/GPoliceNative.ini",directory);
    write_file("; keep this comment\n[Native]\nConfigVersion=1\n[Mouse]\nSensitivityX=250\nSensitivityY=75\n[MouseBindings]\nFire=4\nScan=2\nWeaponSelectUp=9\nWeaponSelectDown=10\n");
    assert(!gp_config_read(&live,path,error,sizeof error));recomp_host_init();assert(hle_vm_reserve(0x400000,0x140000)==0x400000);
    MEM32(0x5009b4)=0x50097c;memcpy(hle_ptr(0x50097c),layout,56);memcpy(hle_ptr(0x52cd80),layout,56);
    MEM32(0x504d40)=0x504aea;
    uint32_t name=hle_guest_strdup(" KEY_Q\n");memcpy(hle_ptr(0x504aea),&name,4);MEM8(0x504aee)=0x10;
    name=hle_guest_strdup(" KEY_E\n");memcpy(hle_ptr(0x504aef),&name,4);MEM8(0x504af3)=0x12;
    g_eax=1;g_ecx=2;g_edx=3;g_esp=4;g_ebx=5;g_esi=6;g_edi=7;g_ebp=8;g_flag_k=9;g_flag_a=10;g_flag_b=11;g_flag_cf=1;
    gp_mouse_menu_configure(path,&live,apply,&applied);assert(gp_mouse_menu_available());
    assert(!gp_mouse_menu_pointer_activity(1,1,1));
    open_menu();assert(get_float()==1.5f&&MEM32(0x52cdb8+16)==0x21);key_state(0x21);save_menu(1);
    assert(applied==1&&setting("Mouse","SensitivityX")==250&&setting("Mouse","SensitivityY")==75&&setting("MouseBindings","Fire")==4);
    assert(setting("MouseBindings","WeaponSelectUp")==9&&setting("MouseBindings","WeaponSelectDown")==10);key_state(0x21);
    open_menu();char *before=read_file();gp_mouse_menu_settings_before();assert(gp_mouse_menu_defaults());memcpy(hle_ptr(0x52cdb8),hle_ptr(0x52cd80),56);
    gp_mouse_menu_save();gp_mouse_menu_settings_after();char *after=read_file();assert(!strcmp(before,after));free(before);free(after);assert(applied==1);key_state(0x21);
    open_menu();set_float(1.1f);MEM8(0x504fd3)=1;MEM32(0x52cdb8+16)=0xf2;save_menu(1);
    assert(applied==2&&setting("Mouse","SensitivityX")==110&&setting("Mouse","SensitivityY")==110&&setting("Mouse","InvertY")==1&&setting("MouseBindings","Fire")==3);key_state(0x21);
    open_menu();MEM32(0x52cdb8+16)=0x22;save_menu(1);assert(setting("MouseBindings","Fire")==0);key_state(0x22);
    open_menu();gp_mouse_menu_settings_before();assert(gp_mouse_menu_defaults());memcpy(hle_ptr(0x52cdb8),hle_ptr(0x52cd80),56);gp_mouse_menu_commit();gp_mouse_menu_save();gp_mouse_menu_settings_after();
    assert(setting("Mouse","SensitivityX")==100&&setting("Mouse","SensitivityY")==100&&!setting("Mouse","InvertY"));
    assert(setting("MouseBindings","Fire")==1&&setting("MouseBindings","Scan")==2&&setting("MouseBindings","WeaponSelectUp")==9&&setting("MouseBindings","WeaponSelectDown")==10);key_state(0x22);
    /* A new explicit assignment after Defaults still wins over the wheel default. */
    open_menu();gp_mouse_menu_settings_before();assert(gp_mouse_menu_defaults());memcpy(hle_ptr(0x52cdb8),hle_ptr(0x52cd80),56);
    MEM32(0x52cdb8+12*4)=0xf2;gp_mouse_menu_commit();gp_mouse_menu_save();gp_mouse_menu_settings_after();
    assert(setting("MouseBindings","WeaponSelectUp")==3&&setting("MouseBindings","WeaponSelectDown")==10);key_state(0x22);
    unsigned accepted=applied;open_menu();set_float(1.2f);
    write_file("; external edit wins\n[Native]\nConfigVersion=1\n[Mouse]\nSensitivityX=130\n");save_menu(1);
    assert(applied==accepted&&setting("Mouse","SensitivityX")==130&&strstr(gp_mouse_menu_error(),"outside"));key_state(0x22);
    open_menu();MEM8(0x504fd3)=1;write_file("; external unrelated comment\n[Native]\nConfigVersion=1\n[Mouse]\nSensitivityX=130\n[Graphics]\nVSync=true\n");save_menu(1);
    assert(applied==accepted+1&&setting("Graphics","VSync")&&setting("Mouse","InvertY"));after=read_file();assert(strstr(after,"; external unrelated comment"));free(after);key_state(0x22);
    assert(g_eax==1&&g_ecx==2&&g_edx==3&&g_esp==4&&g_ebx==5&&g_esi==6&&g_edi==7&&g_ebp==8&&g_flag_k==9&&g_flag_a==10&&g_flag_b==11&&g_flag_cf==1);
    gp_mouse_menu_configure(NULL,NULL,NULL,NULL);assert(!gp_mouse_menu_available()&&!gp_mouse_menu_defaults());
    assert(!unlink(path)&&!rmdir(directory));
    puts("PASS: native mouse chooser/session ownership, keyboard preservation, range/independent axes, button4/wheel preservation, OK/live apply, Cancel/defaults no-write, explicit key edits, defaults, external conflict/merge and CPU state");
}
