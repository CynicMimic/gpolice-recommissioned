#define _GNU_SOURCE
#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include "crash.h"
#include "crash_context.h"
#include <pthread.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <unistd.h>

uint32_t g_eax,g_ecx,g_edx,g_esp,g_ebx,g_esi,g_edi,g_ebp,g_cur_func;
uint32_t g_icall_trace[128],g_icall_from[128],g_icall_trace_idx,g_icall_count;
ptrdiff_t g_mem_base;
recomp_func_t recomp_lookup(uint32_t va){(void)va;return NULL;}
recomp_func_t recomp_lookup_manual(uint32_t va){(void)va;return NULL;}
recomp_func_t recomp_lookup_import(uint32_t va){(void)va;return NULL;}
static void *worker(void *arg){(void)arg;raise(SIGBUS);return NULL;}
__attribute__((noinline)) static int overflow(unsigned depth) {
    volatile unsigned char space[8192];space[depth&8191]=(unsigned char)depth;
    return overflow(depth+1)+space[(depth+1)&8191];
}
int main(int argc,char **argv) {
    struct rlimit limit={0,0};setrlimit(RLIMIT_CORE,&limit);
    if(gp_crash_install()){perror("gp_crash_install");return 70;}
    gp_crash_context_graphics("renderer=legacy OpenGLVersion=2.1 actual=4.5 Compatibility feature_level=2.1");
    g_cur_func=0x47db90;g_eax=0x12345678;g_ecx=0x87654321;g_edx=0x10203040;
    g_esp=0x104ff000;g_ebx=0x12100000;g_esi=0x520000;g_edi=0x530000;g_ebp=0x104ff100;
    for(unsigned i=0;i<140;i++){g_icall_trace[i&127]=0x400000+i;g_icall_from[i&127]=0x410000+i;}
    g_icall_trace_idx=140;
    for(unsigned i=0;i<12;i++){
        char event[1400];snprintf(event,sizeof event,"test-event=%u transition=return-to-menu",i);
        if(argc>1&&!strcmp(argv[1],"long")){size_t n=strlen(event);memset(event+n,'x',sizeof event-n-1);event[sizeof event-1]=0;}
        gp_crash_context_event(event);
    }
    gp_crash_context_state("phase=frontend mission_index=3 graphics animation=3 gamma=10");
    gp_crash_context_failure("fatal texture=0051cc7c PAL metadata=4096/4096");
    const char *mode=argc>1?argv[1]:"abort";
    if(!strcmp(mode,"clean"))return 0;
    if(!strcmp(mode,"strict")) {
        uint32_t _flag_k=0,_flag_a=0,_flag_b=0,_cf=0;
        RECOMP_ICALL(0x417d08);
    } else if(!strcmp(mode,"segv")) {
        void *guard=mmap(NULL,4096,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
        if(guard==MAP_FAILED)return 71;
        *(volatile uint32_t *)guard=1;
    } else if(!strcmp(mode,"overflow")) {
        limit=(struct rlimit){256*1024,256*1024};setrlimit(RLIMIT_STACK,&limit);
        return overflow(1);
    } else if(!strcmp(mode,"worker")) {
        pthread_t t;if(pthread_create(&t,NULL,worker,NULL))return 72;pthread_join(t,NULL);
    } else if(!strcmp(mode,"fpe"))raise(SIGFPE);
    else if(!strcmp(mode,"ill"))raise(SIGILL);
    else abort();
    return 73;
}
