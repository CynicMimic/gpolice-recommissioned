#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "crash.h"
#include "crash_context.h"
#include "../../shared/crash_host.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <ucontext.h>
#include <unistd.h>

/* The runtime owns this diagnostic state. No guest address is dereferenced. */
extern uint32_t g_eax,g_ecx,g_edx,g_esp,g_ebx,g_esi,g_edi,g_ebp,g_cur_func;
extern uint32_t g_icall_trace[128],g_icall_from[128],g_icall_trace_idx;
_Static_assert(ATOMIC_INT_LOCK_FREE==2,"Crash guard requires lock-free atomics");
static atomic_uint handling;
static int report_fd=-1;
static char build[65]="not supplied by launcher";
static unsigned char alternate_stack[64*1024] __attribute__((aligned(16)));
static pthread_t main_thread;
typedef struct {char bytes[16384];size_t length;} buffer;

/* Small local formatters: no stdio, malloc, locks, locale or unwind machinery. */
static void put(buffer *b,const char *text) {
    while(*text && b->length<sizeof b->bytes)b->bytes[b->length++]=*text++;
}
static void hex(buffer *b,uint64_t value,unsigned width) {
    put(b,"0x");
    for(unsigned i=width;i>0;i--) {
        char c="0123456789abcdef"[(value>>((i-1)*4))&15];
        if(b->length<sizeof b->bytes)b->bytes[b->length++]=c;
    }
}
static void decimal(buffer *b,int value) {
    char digits[16];unsigned n=0,v;
    if(value<0){put(b,"-");v=0u-(unsigned)value;}else v=(unsigned)value;
    do {digits[n++]=(char)('0'+v%10);v/=10;}while(v && n<sizeof digits);
    while(n && b->length<sizeof b->bytes)b->bytes[b->length++]=digits[--n];
}
static void field(buffer *b,const char *key,uint32_t value) {put(b,key);hex(b,value,8);put(b," ");}
static void emit(int fd,const buffer *b) {
    size_t offset=0;
    for(int attempt=0;fd>=0 && offset<b->length && attempt<8;attempt++) {
        ssize_t n=write(fd,b->bytes+offset,b->length-offset);
        if(n>0)offset+=(size_t)n;else if(n<0 && errno==EINTR)continue;else break;
    }
}
static const char *signal_name(int sig) {
    switch(sig){case SIGABRT:return "SIGABRT";case SIGSEGV:return "SIGSEGV";
    case SIGBUS:return "SIGBUS";case SIGILL:return "SIGILL";case SIGFPE:return "SIGFPE";default:return "UNKNOWN";}
}
static void crashed(int sig,siginfo_t *info,void *context) {
    if(atomic_exchange_explicit(&handling,1,memory_order_relaxed))_exit(128+sig);
    buffer b={.length=0};
    put(&b,"\n[gpolice-crash-v1]\nbuild_sha256=");put(&b,build);
    put(&b,"\nsignal=");put(&b,signal_name(sig));put(&b," number=");decimal(&b,sig);put(&b,"\n");
    put(&b,crash_host);
    crash_incident incident={0};
    describe_incident(&incident,info,context);put(&b,incident.data);
    /* Linux pthread_t is scalar; avoid pthread_equal, which is not in the
     * POSIX async-signal-safe list. pthread_self is explicitly permitted. */
    put(&b,"\nthread=");put(&b,pthread_self()==main_thread?"main":"worker");
    put(&b,"\nguest_state=best-effort shared machine snapshot; not a native backtrace\n");
    field(&b,"function=",g_cur_func);put(&b,"\n");
    field(&b,"eax=",g_eax);field(&b,"ecx=",g_ecx);field(&b,"edx=",g_edx);field(&b,"ebx=",g_ebx);put(&b,"\n");
    field(&b,"esp=",g_esp);field(&b,"ebp=",g_ebp);field(&b,"esi=",g_esi);field(&b,"edi=",g_edi);put(&b,"\n");
    uint32_t end=g_icall_trace_idx,count=end<32?end:32;
    put(&b,"recent_indirect_calls_oldest_first (from -> target):\n");
    for(uint32_t i=end-count;i!=end;i++) {
        hex(&b,g_icall_from[i&127],8);put(&b," -> ");hex(&b,g_icall_trace[i&127],8);put(&b,"\n");
    }
    b.length+=gp_crash_context_copy(b.bytes+b.length,sizeof b.bytes-b.length);
    put(&b,"[end-gpolice-crash]\n");
    emit(report_fd,&b);emit(STDERR_FILENO,&b);
    /* SA_RESETHAND restored the default action. Queue the original signal on
     * this thread; it terminates on handler return with the original status. */
    if(raise(sig))_exit(128+sig);
}

int gp_crash_install(void) {
    const char *sha=getenv("GP_BUILD_SHA256"),*fd_text=getenv("GP_CRASH_FD");
    if(sha) {
        unsigned i=0;
        for(;i<64 && ((sha[i]>='0'&&sha[i]<='9')||(sha[i]>='a'&&sha[i]<='f'));i++);
        if(i==64 && !sha[i]) {for(i=0;i<64;i++)build[i]=sha[i];build[64]=0;}
    }
    if(fd_text && *fd_text) {
        char *end;errno=0;long n=strtol(fd_text,&end,10);struct stat st;
        if(errno || *end || n<3 || n>0x7fffffff || fstat((int)n,&st) || !S_ISREG(st.st_mode) || st.st_uid!=geteuid()) {errno=EINVAL;return -1;}
        report_fd=fcntl((int)n,F_DUPFD_CLOEXEC,3);
        if(report_fd<0)return -1;
    }
    collect_crash_host();
    main_thread=pthread_self();
    stack_t stack={.ss_sp=alternate_stack,.ss_size=sizeof alternate_stack,.ss_flags=0};
    if(sigaltstack(&stack,NULL))return -1;
    struct sigaction action={.sa_sigaction=crashed,.sa_flags=SA_SIGINFO|SA_ONSTACK|SA_RESETHAND};
    sigfillset(&action.sa_mask);
    const int signals[]={SIGABRT,SIGSEGV,SIGBUS,SIGILL,SIGFPE};
    for(unsigned i=0;i<sizeof signals/sizeof signals[0];i++)if(sigaction(signals[i],&action,NULL))return -1;
    return 0;
}

void gp_crash_exit_status(int status) {
    buffer b={.length=0};
    put(&b,"[gpolice-exit] status=");decimal(&b,status);put(&b,"\nbuild_sha256=");put(&b,build);put(&b,"\n");
    put(&b,crash_host);
    crash_incident incident={0};
    describe_incident(&incident,NULL,NULL);put(&b,incident.data);
    b.length+=gp_crash_context_copy(b.bytes+b.length,sizeof b.bytes-b.length);
    put(&b,"[end-gpolice-crash]\n");
    emit(report_fd,&b);emit(STDERR_FILENO,&b);
}
