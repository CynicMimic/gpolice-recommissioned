/* Paired with backedge_yield.py, which generates the polling function from
 * actual x86 bytes. Two real guest threads exchange flags without guest APIs
 * in either polling loop. No game, SDL device or desktop is launched. */
#define RECOMP_GENERATED_CODE
#include "host.h"
#include "win32hle.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "backedge_poll.h"
#define MAIN_VA 0x402000u
#define WORKER_VA 0x403000u
#define ROUNDS 32
static uint32_t shared, worker_handle;
static unsigned handoffs;
static void (*host_yield)(void);
extern volatile unsigned hle_dbg_handed;

typedef struct {
    uint32_t gp[8], flags[4], fs, gs, cur, mxcsr;
    uint16_t seg[6], cw;
    int top;
    recomp_fp_t st[8]; int64_t integers[8]; uint64_t mm[8]; xmm_t xmm[8];
} cpu_state;
static void snapshot(cpu_state *s) {
    memset(s, 0, sizeof *s);
    uint32_t gp[] = {g_eax,g_ecx,g_edx,g_esp,g_ebx,g_esi,g_edi,g_ebp}; memcpy(s->gp,gp,sizeof gp);
    uint32_t fl[] = {g_flag_k,g_flag_a,g_flag_b,g_flag_cf}; memcpy(s->flags,fl,sizeof fl);
    s->fs=g_fs_base; s->gs=g_gs_base; s->cur=g_cur_func; s->mxcsr=g_mxcsr;
    uint16_t seg[] = {g_seg_cs,g_seg_ds,g_seg_es,g_seg_fs,g_seg_gs,g_seg_ss}; memcpy(s->seg,seg,sizeof seg);
    s->cw=g_fpu_cw; s->top=g_fp_top;
    memcpy(s->st,g_st,sizeof g_st); memcpy(s->integers,g_st_i64,sizeof g_st_i64);
    memcpy(s->mm,g_mm,sizeof g_mm); memcpy(s->xmm,g_xmm,sizeof g_xmm);
}
static void checked_yield(void) {
    cpu_state before, after; snapshot(&before); unsigned n=hle_dbg_handed;
    host_yield(); snapshot(&after);
    /* x87 storage padding is copied by the runtime, not interpreted. */
    assert(!memcmp(&before,&after,sizeof before));
    if(hle_dbg_handed!=n) handoffs++;
    /* A foreign hook may use global flag scratch. Local lazy flags must remain
     * authoritative, including immediately after this backedge's handoff. */
    g_flag_k=FK_EFLAGS; g_flag_a=0; g_flag_b=0xfeed; g_flag_cf=0;
}
static void seed(uint32_t id) {
    g_eax=0x100+id; g_ecx=0x200+id; g_edx=0x300+id; g_ebx=0x400+id;
    g_esi=0x500+id; g_edi=0x600+id; g_ebp=0x700+id;
    g_flag_k=FK_EFLAGS; g_flag_a=id==1?0x801:0x44; g_flag_b=id*17; g_flag_cf=id&1;
    g_seg_cs=id+1; g_seg_ds=id+2; g_seg_es=id+3; g_seg_fs=id+4; g_seg_gs=id+5; g_seg_ss=id+6;
    g_gs_base=0x87650000+id; g_fp_top=id; g_fpu_cw=id==1?0x037f:0x0b7f; g_mxcsr=id==1?0x1f80:0x5f80;
    for(int i=0;i<8;i++) {
        g_st[i]=(recomp_fp_t)(id*10+i)+0x1p-55L;
        g_st_i64[i]=INT64_C(0x123456789abcde00)+id*8+i;
        g_mm[i]=UINT64_C(0x1234567800000000)+id*8+i;
        for(int j=0;j<4;j++) g_xmm[i].u32[j]=0x70000000+id*100+i*4+j;
    }
}
static void poll(uint32_t addr) {
    uint32_t args[]={addr}; hle_call_guest(0x401000u,1,args);
    assert(MEM8(addr)==1); /* A lost lazy ZF can cause a false loop exit. */
}
static void worker(void) {
    seed(2); cpu_state expected, got; snapshot(&expected);
    MEM8(shared)=1;
    for(unsigned round=0;round<ROUNDS;round++) {
        poll(shared+4+round*2);
        snapshot(&got); assert(!memcmp(&expected,&got,sizeof got));
        MEM8(shared+5+round*2)=1;
    }
    g_eax=0x2468; g_esp+=8;
}
static void main_guest(void) {
    seed(1); cpu_state expected, got; snapshot(&expected);
    uint32_t args[]={0,0,WORKER_VA,0,0,0};
    worker_handle=hle_call_guest(hle_resolve("CreateThread"),6,args); assert(worker_handle);
    /* Worker enters its own polling loop before this thread supplies a flag. */
    poll(shared);
    for(unsigned round=0;round<ROUNDS;round++) {
        snapshot(&got); assert(!memcmp(&expected,&got,sizeof got));
        MEM8(shared+4+round*2)=1;
        poll(shared+5+round*2);
    }
    snapshot(&got); assert(!memcmp(&expected,&got,sizeof got));
    g_eax=0x1357; g_esp+=4;
}
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0x401000u,sub_00401000},{MAIN_VA,main_guest},{WORKER_VA,worker}};
const uint32_t recomp_dispatch_count=3;
int main(void) {
    recomp_host_init(); shared=hle_va(hle_alloc(128));
    host_yield=recomp_yield_hook; assert(host_yield); recomp_yield_hook=checked_yield;
    assert(hle_call_guest(MAIN_VA,0,NULL)==0x1357);
    uint32_t args[]={worker_handle,2000}; assert(!hle_call_guest(hle_resolve("WaitForSingleObject"),2,args));
    args[1]=shared+100; assert(hle_call_guest(hle_resolve("GetExitCodeThread"),2,args)); assert(MEM32(shared+100)==0x2468);
    assert(handoffs>=ROUNDS); assert(hle_call_guest(hle_resolve("CloseHandle"),1,args));
    printf("backedge threads: %u handoffs, %u flag exchanges; GPR/lazy flags/x87/integer sidecars/MMX/SSE/MXCSR/segments/TLS all preserved\n",handoffs,ROUNDS);
}
