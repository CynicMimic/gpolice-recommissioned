/* The optional argument maps OEM data only; it never starts game code or writes
 * the reference file. Without it, an independent token-table fixture is used. */
#include "host.h"
#include "pe_format.h"
#include "win32hle.h"
#include "keyboard_config.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
static GPConfig config;
static char error[256];
static const unsigned wanted[14]={0xd0,0xc8,0x1e,0x20,0x21,0x11,0x1f,0x2a,255,0x39,0x1d,0x2e,0x2f,255};
static void option(const char *section,const char *key,const char *value) {
    char *out=(char *)gp_config_string(&config,section,key);assert(out);snprintf(out,GP_CONFIG_VALUE_SIZE,"%s",value);
}
static void default_options(void) {gp_config_defaults(&config);option("Controls","ApplyKeyboard","true");}
static void unchanged(void) {
    for(unsigned i=0;i<14;++i){assert(MEM32(0x50097c+i*4)==0x1100+i);assert(MEM32(0x52cd80+i*4)==0x2200+i);assert(MEM32(0x52cdb8+i*4)==0x3300+i);}
    assert(MEM32(0x506d48)==0xe2&&MEM32(0x5324b8)==0xe2&&MEM32(0x5009b4)==0x50097c);
}
static void before(void) {
    for(unsigned i=0;i<14;++i){MEM32(0x50097c+i*4)=0x1100+i;MEM32(0x52cd80+i*4)=0x2200+i;MEM32(0x52cdb8+i*4)=0x3300+i;}
    MEM32(0x506d48)=MEM32(0x5324b8)=0xe2;MEM32(0x5009b4)=0x50097c;
}
static void reject(const char *section,const char *key,const char *value,const char *message) {
    default_options();option(section,key,value);before();gp_keyboard_configure(&config);
    assert(gp_keyboard_config_apply(error,sizeof error)==-1&&strstr(error,message));unchanged();
}
static void table_fixture(void) {
    static const struct {const char *name;unsigned code;} entries[]={
        {"KEY_DOWN",0xd0},{"KEY_UP",0xc8},{"KEY_A",0x1e},{"KEY_D",0x20},{"KEY_F",0x21},
        {"KEY_W",0x11},{"KEY_S",0x1f},{"KEY_L_SHIFT",0x2a},{"KEY_SPACE",0x39},{"KEY_L_CTRL",0x1d},
        {"KEY_G",0x22},{"KEY_T",0x14},{"KEY_C",0x2e},{"KEY_V",0x2f},{"KEY_Q",0x10},{"KEY_E",0x12},{"KEY_ESC",1},
        {"KEY_ENTER",0x1c},{"KEY_KP_ENTER",0x9c},{"KEY_F2",0x3c},{"KEY_F3",0x3d},{"KEY_F4",0x3e},{"KEY_F8",0x42},{"KEY_F9",0x43},
        {"KEY_KP_9",0x49},{"KEY_NUM_LOCK",0x45},{"KEY_KP_NUMLOCK",0x45},{"KEY_MOUSE1",0xf0},
        {"JOY_F1",0x86}
    };
    MEM32(0x504d40)=0x504aea;
    for(unsigned i=0;i<sizeof entries/sizeof entries[0];++i) {
        char token[80];snprintf(token,sizeof token," %s\n",entries[i].name);
        uint32_t name=hle_guest_strdup(token);memcpy(hle_ptr(0x504aea+i*5),&name,4);MEM8(0x504aea+i*5+4)=entries[i].code;
    }
}
static void original_table(const char *path) {
    /* OEM Watcom VirtualSize is zero. Read its initialized DGROUP raw data
     * directly, matching the existing prepare.py rule; never map/run code. */
    FILE *file=fopen(path,"rb");assert(file);pe_dos_header dos;pe_nt_headers32 nt;
    assert(fread(&dos,sizeof dos,1,file)==1&&dos.e_magic==0x5a4d);
    assert(!fseek(file,dos.e_lfanew,SEEK_SET)&&fread(&nt,sizeof nt,1,file)==1);
    assert(nt.Signature==0x4550&&nt.OptionalHeader.Magic==0x10b&&nt.OptionalHeader.ImageBase==0x400000);
    long offset=dos.e_lfanew+4+sizeof nt.FileHeader+nt.FileHeader.SizeOfOptionalHeader;int found=0;
    for(unsigned i=0;i<nt.FileHeader.NumberOfSections;++i) {
        pe_section_header section;
        assert(!fseek(file,offset+i*sizeof section,SEEK_SET)&&fread(&section,sizeof section,1,file)==1);
        if(memcmp(section.Name,"DGROUP\0\0",8))continue;
        assert(section.VirtualAddress==0xf9000&&section.SizeOfRawData==0x33000&&section.PointerToRawData);
        assert(!fseek(file,section.PointerToRawData,SEEK_SET));
        assert(fread(hle_ptr(0x400000+section.VirtualAddress),section.SizeOfRawData,1,file)==1);++found;
    }
    assert(found==1);fclose(file);
}
int main(int argc,char **argv) {
    /* Disabled means no guest-memory access, even before a memory arena exists. */
    gp_keyboard_configure(NULL);assert(gp_keyboard_config_apply(error,sizeof error)==0);
    gp_config_defaults(&config);option("Keyboard","Fire","KEY_NOT_REAL");gp_keyboard_configure(&config);
    assert(gp_keyboard_config_apply(error,sizeof error)==0);
    recomp_host_init();
    assert(hle_vm_reserve(0x400000,0x140000)==0x400000);
    if(argc==2)original_table(argv[1]);else table_fixture();
    g_eax=1;g_ecx=2;g_edx=3;g_esp=4;g_ebx=5;g_esi=6;g_edi=7;g_ebp=8;
    g_flag_k=9;g_flag_a=10;g_flag_b=11;g_flag_cf=1;
    g_fp_top=3;g_fpu_cw=0x77f;for(unsigned i=0;i<8;++i)g_st[i]=(recomp_fp_t)(i+.125);
    before();unchanged();gp_keyboard_configure(&config);assert(!gp_keyboard_config_apply(error,sizeof error));unchanged();
    default_options();gp_keyboard_configure(&config);int applied=gp_keyboard_config_apply(error,sizeof error);
    if(applied!=1)fprintf(stderr,"Keyboard apply failed: %s (table=%08x, active=%08x)\n",error,MEM32(0x504d40),MEM32(0x5009b4));
    assert(applied==1);
    for(unsigned i=0;i<14;++i){assert(MEM32(0x50097c+i*4)==wanted[i]&&MEM32(0x52cd80+i*4)==wanted[i]);assert(MEM32(0x52cdb8+i*4)==0x3300+i);}
    assert(MEM32(0x506d48)==0xe0&&MEM32(0x5324b8)==0xe2); /* Original startup performs the next copy. */
    /* Later menu edits remain live until another explicit original CFG load. */
    MEM32(0x50097c+4*4)=0x22;option("Controls","ApplyKeyboard","false");gp_keyboard_configure(&config);
    assert(!gp_keyboard_config_apply(error,sizeof error)&&MEM32(0x50097c+4*4)==0x22);
    reject("Keyboard","Fire","KEY_NOT_REAL","invalid");reject("Keyboard","Fire","KEY_MOUSE1","invalid");
    reject("Keyboard","Fire","KEY_ESC","reserved");reject("Keyboard","Fire","KEY_ENTER","reserved");
    reject("Keyboard","Fire","KEY_KP_ENTER","reserved");

    reject("Keyboard","Fire","KEY_DOWN","same physical");reject("Keyboard","Fire","KEY_Q","strafe");
    reject("Strafe","Left","KEY_E","strafe");
    default_options();option("Keyboard","Scan","KEY_NUM_LOCK");option("Keyboard","Weapon_Select_Down","KEY_KP_NUMLOCK");
    before();gp_keyboard_configure(&config);assert(gp_keyboard_config_apply(error,sizeof error)==-1&&strstr(error,"same physical"));unchanged();
    default_options();option("FreeCamera","Enabled","false");option("Debug","FOVNumpad","false");option("Strafe","Enabled","false");
    option("Keyboard","Fire","KEY_F8");option("Keyboard","Scan","KEY_KP_9");option("Keyboard","Weapon_Select_Down","KEY_Q");
    gp_keyboard_configure(&config);assert(gp_keyboard_config_apply(error,sizeof error)==1);
    assert(MEM32(0x50097c+4*4)==0x42&&MEM32(0x50097c+8*4)==0x49&&MEM32(0x50097c+13*4)==0x10);
    before();MEM32(0x504d40)=0;assert(gp_keyboard_config_apply(error,sizeof error)==-1);unchanged();MEM32(0x504d40)=0x504aea;
    before();MEM32(0x5009b4)=0;assert(gp_keyboard_config_apply(error,sizeof error)==-1);MEM32(0x5009b4)=0x50097c;unchanged();
    assert(g_eax==1&&g_ecx==2&&g_edx==3&&g_esp==4&&g_ebx==5&&g_esi==6&&g_edi==7&&g_ebp==8);
    assert(g_flag_k==9&&g_flag_a==10&&g_flag_b==11&&g_flag_cf==1&&g_fp_top==3&&g_fpu_cw==0x77f);
    for(unsigned i=0;i<8;++i)assert(g_st[i]==(recomp_fp_t)(i+.125));
    puts(argc==2?"PASS: real OEM token-table native keyboard override, optional preservation and transactional validation":"PASS: native keyboard override, disabled no-access, original table lookup, KEY_NONE, physical aliases, reservations, transactional rejection, menu preservation and CPU state");
    return 0;
}
