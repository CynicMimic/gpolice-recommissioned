#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include <assert.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
uint32_t g_eax,g_ecx,g_edx,g_ebx,g_esp,g_ebp,g_esi,g_edi,g_cur_func;
uint32_t g_icall_trace[ICALL_TRACE_SIZE],g_icall_from[ICALL_TRACE_SIZE],g_icall_trace_idx,g_icall_count;
ptrdiff_t g_mem_base;
static int called;
static void known(void) { called++;g_esp+=4; }
recomp_func_t recomp_lookup(uint32_t va) { return va==0x1234 ? known : NULL; }
recomp_func_t recomp_lookup_import(uint32_t va) { (void)va;return NULL; }
recomp_func_t recomp_lookup_manual(uint32_t va) { (void)va;return NULL; }
static void dispatch(int tail,uint32_t va) {
    uint32_t _flag_k=0,_flag_a=0,_flag_b=0,_cf=0;
    if(tail) { RECOMP_ITAIL(va); } else { RECOMP_ICALL(va); }
}
int main(void) {
    struct rlimit lim={0,0};setrlimit(RLIMIT_CORE,&lim);
    unsigned char stack[512];g_mem_base=(ptrdiff_t)stack-0x1000;g_esp=0x1100;
    dispatch(0,0x1234);assert(called==1 && g_esp==0x1100);
    dispatch(1,RECOMP_RETADDR);assert(called==1 && g_esp==0x1100);
    for(int tail=0;tail<2;tail++) {
        pid_t pid=fork();assert(pid>=0);
        if(!pid) { dispatch(tail,0xbad);_exit(0); }
        int status;assert(waitpid(pid,&status,0)==pid);
        assert(WIFSIGNALED(status) && WTERMSIG(status)==SIGABRT);
    }
    puts("strict dispatch: resolved call and sentinel return pass; missing ICALL/ITAIL abort");
}
