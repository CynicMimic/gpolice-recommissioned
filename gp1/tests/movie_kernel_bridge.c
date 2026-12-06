/* Only the offline differential test loads this library. No emulator or
 * instruction decoder is linked into the native application. */
#define _GNU_SOURCE
#include "../src/movie_kernel.h"
#include <sys/mman.h>
#include <stdint.h>
#include <stdlib.h>
uint32_t g_eax,g_ecx,g_edx,g_ebx,g_esp,g_ebp,g_esi,g_edi;
ptrdiff_t g_mem_base;
int movie_test_init(void) {
    void *p=mmap(NULL,0x100000000ull,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);
    if(p==MAP_FAILED)return 0;
    g_mem_base=(ptrdiff_t)p;return 1;
}
void *movie_test_memory(uint32_t address){return (void*)ADDR(address);}
int movie_test_call(uint32_t target,uint32_t *r) {
    recomp_func_t fn=gp_movie_lookup(target);if(!fn)return 0;
    g_eax=r[0];g_ebx=r[1];g_ecx=r[2];g_edx=r[3];g_esi=r[4];g_edi=r[5];g_ebp=r[6];g_esp=r[7];
    g_flag_k=FK_EFLAGS;g_flag_a=r[8];g_flag_b=0;g_flag_cf=r[8]&1;
    fn();
    r[0]=g_eax;r[1]=g_ebx;r[2]=g_ecx;r[3]=g_edx;r[4]=g_esi;r[5]=g_edi;r[6]=g_ebp;r[7]=g_esp;
    r[8]=recomp_eflags(g_flag_k,g_flag_a,g_flag_b,g_flag_cf,(r[8]&0x400)?-1:1);
    return 1;
}
