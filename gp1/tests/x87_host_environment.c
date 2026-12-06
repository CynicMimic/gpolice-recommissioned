/* The generated arithmetic must not leave guest PC/RC or exception state in
 * SDL/libm/native code. Also reject unsupported unmasked guest exceptions. */
#include "recomp_types.h"
#include <assert.h>
#include <fenv.h>
#include <sys/wait.h>
#include <unistd.h>
#include <signal.h>
#include <sys/resource.h>

typedef struct { uint16_t cw, r1, sw, r2, tag, r3; unsigned char rest[16]; } x87_env;
static void snapshot(x87_env *out) {
    __asm__ volatile("fnstenv %0\n\tfldenv %0" : "=m"(*out) :: "memory");
}
static unsigned mxcsr(void) { unsigned v;__asm__ volatile("stmxcsr %0":"=m"(v));return v; }
int main(void) {
    x87_env original, before, after;
    snapshot(&original);
    struct rlimit limit={0,0};setrlimit(RLIMIT_CORE,&limit);
    uint16_t host_cw=0x0b7f; /* host upward rounding, deliberately unlike guest */
    __asm__ volatile("fldcw %0"::"m"(host_cw):"memory");
    /* Give host x87 a sticky precision exception that each helper must retain. */
    double third;
    __asm__ volatile("fld1\n\tfldpi\n\tfdivrp\n\tfstpl %0":"=m"(third)::"st","st(1)","memory");
    snapshot(&before); unsigned mx_before=mxcsr();
    volatile recomp_fp_t result=fp_mul_cw(1.0000000000000000001L,1.0L,0x007f);
    snapshot(&after);
    fprintf(stderr,"before %04x %04x %04x after %04x %04x %04x\n",before.cw,before.sw,before.tag,after.cw,after.sw,after.tag);
    assert(before.cw==after.cw && (before.sw & 0x38ff)==(after.sw & 0x38ff) && before.tag==after.tag);
    assert(mx_before==mxcsr());
    assert(result==1.0L);
    __asm__ volatile("fldenv %0"::"m"(original):"memory");
    pid_t pid=fork();assert(pid>=0);
    if (!pid) { (void)fp_mul_cw(1.0L,2.0L,0x037e);_exit(0); }
    int status;assert(waitpid(pid,&status,0)==pid);
    assert(WIFSIGNALED(status) && WTERMSIG(status)==SIGABRT);
    puts("x87 host control/exception state/TOP/tag/MXCSR preserved; unmasked guest exceptions rejected");
}
