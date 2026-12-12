/* Native binding for the real recompilation resource allocator. Only the
 * canonical resource owner, CPU image allocator and verified callback installer
 * are called; no
 * legacy graphics API is involved. */
#include "win32hle.h"
#include "oem_resources.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* Engine reads come from the thread that holds the machine, so they take the
 * owner path: the same acceptance and bytes as hle_vm_read, without the
 * reservation lock inside ranges already validated since the last release
 * (Rewrite 1, 9 December 2026; docs/FRAMERATE-REWRITES.md). GP_READ_ORACLE=1
 * repeats every read through hle_vm_read and stops on any difference. */
static int read_oracle=-1,owned_reads=-1;
/* GP_OWNED_READS=0 sends engine reads through hle_vm_read again, so one player
 * can compare the two paths. */
int gp_owned_reads(void){
    if(owned_reads<0){const char *v=getenv("GP_OWNED_READS");owned_reads=!(v&&!strcmp(v,"0"));
        if(!owned_reads)fprintf(stderr,"[owned-reads] off: engine reads take the checked path (GP_OWNED_READS=0)\n");}
    return owned_reads;
}
static int read_memory(void *context,uint32_t address,void *out,size_t size){
    (void)context;
    if(!gp_owned_reads())return hle_vm_read(address,out,size);
    if(read_oracle<0){const char *v=getenv("GP_READ_ORACLE");read_oracle=v&&!strcmp(v,"1");
        if(read_oracle)fprintf(stderr,"[read-oracle] comparing owner reads with checked reads\n");}
    if(!read_oracle)return hle_vm_read_owned(address,out,size);
    static uint8_t a[65536],b[65536];
    if(size>sizeof a)return hle_vm_read(address,out,size);
    memset(a,0xA5,size);memset(b,0x5A,size);
    int x=hle_vm_read_owned(address,a,size),y=hle_vm_read(address,b,size);
    if(x!=y||(x&&memcmp(a,b,size))){
        fprintf(stderr,"[read-oracle] MISMATCH address=%08x size=%zu owner=%d checked=%d\n",address,size,x,y);abort();
    }
    if(x)memcpy(out,a,size);
    return x;
}
static int write_memory(void *context,uint32_t address,const void *data,size_t size){
    (void)context;uint8_t prior[256];
    if(size>sizeof prior || !(gp_owned_reads()?hle_vm_read_owned(address,prior,size):hle_vm_read(address,prior,size)))return 0;
    /* The resource owner and render calls share the native engine thread;
     * the checked reservation and the engine lease own this data write. */
    memcpy(hle_ptr(address),data,size);return 1;
}
/* Rewrite 3 (11 December 2026): the resident world path
 * (resident_world_draw.c) sets this to give a guest call made inside one of
 * its faces the machine state the lifted loop's callback would give it. */
static void (*guest_call_hook)(void);
void gp_oem_runtime_guest_call_hook(void (*hook)(void)){guest_call_hook=hook;}
static uint32_t call_engine(void *context,uint32_t entry,uint32_t argument){
    (void)context;
    if(entry!=0x47f8b8 && entry!=0x47f888 && entry!=0x493d28 && entry!=0x4aa0d7 && entry!=0x4be0ea)hle_fatal("Unexpected native engine resource/installer entry");
    if(guest_call_hook)guest_call_hook();
    uint32_t saved=g_eax;g_eax=argument;uint32_t result=hle_call_guest(entry,0,NULL);g_eax=saved;return result;
}
gp_oem_memory gp_oem_runtime_memory(void){return (gp_oem_memory){NULL,read_memory,write_memory,call_engine};}
/* Rewrite 3 stage A2 (11 December 2026): host address of guest VA 0, for
 * the bridge's direct reads (engine_bridge.c, textured faces from the native
 * face routine). guest + VA is VA's host address, as ADDR(VA) is. */
const uint8_t *gp_oem_runtime_guest(void){return (const uint8_t *)ADDR(0);}
