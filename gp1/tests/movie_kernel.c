#include "../src/movie_kernel.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
uint32_t g_eax,g_ecx,g_edx,g_ebx,g_esp,g_ebp,g_esi,g_edi;
ptrdiff_t g_mem_base;
static uint32_t value(unsigned row,unsigned index,unsigned word) {
    return 0xfedcba98u+row*0x13579bdu+index*0x54321u+word*0x3141592u;
}
int main(void) {
    g_mem_base=(ptrdiff_t)calloc(1,0x60000);assert(g_mem_base);
    const uint32_t base=UINTPTR_MAX==UINT32_MAX ? (uint32_t)g_mem_base : 0;
    const uint32_t input=base+0x1000,output=base+0x2000,lookup=base+0x10000;
    for(unsigned row=0;row<8;row++)for(unsigned i=0;i<2048;i++)for(unsigned word=0;word<4;word++)
        MEM32(lookup+row*0x8000+i*16+word*4)=value(row,i,word);
    for(unsigned i=0;i<65;i++)MEM16(input+i*2)=(uint16_t)(0x8f73u+i*0x119u);
    assert(!gp_movie_lookup(0x12345678)); /* no implicit binding */
    for(unsigned mask=0;mask<256;mask++)for(unsigned column=0;column<8;column++) {
        memset((void*)ADDR(output),0xa5,128);
        g_eax=0x12345678;g_ecx=0x23456789;g_edx=0x3456789a;g_edi=0x456789ab;
        g_ebp=0x56789abc;g_esi=0x6789abcd;g_esp=0x900;g_ebx=input+column*2;
        g_flag_k=FK_EFLAGS;g_flag_a=0x8d7;g_flag_b=0;g_flag_cf=1;
        gp_movie_execute(mask,lookup,output-input*8);
        assert(g_esp==0x904);
        if(!mask) {
            assert(g_eax==0x12345678 && g_ecx==0x23456789 && g_edx==0x3456789a &&
                   g_edi==0x456789ab && g_ebp==0x56789abc && g_esi==0x6789abcd &&
                   g_ebx==input+column*2 && g_flag_k==FK_EFLAGS && g_flag_a==0x8d7 && g_flag_cf==1);
        } else {
            assert(g_ebx==input+16 && g_edx==output+112);
            unsigned first=0;while(!(mask&(1u<<first)))first++;
            assert(g_esi==lookup+first*0x8000+(MEM16(input+16+first*16)&0x7ff0));
            assert((recomp_eflags(g_flag_k,g_flag_a,g_flag_b,g_flag_cf,1)&0x8c5)==0x44);
        }
        for(unsigned c=0;c<8;c++)for(unsigned word=0;word<4;word++) {
            uint32_t expected=0xa5a5a5a5;
            if(mask && c>=column) {
                expected=0;
                for(unsigned row=0;row<8;row++)if(mask&(1u<<row))
                    expected+=value(row,(MEM16(input+row*16+c*2)&0x7ff0)>>4,word);
            }
            assert(MEM32(output+c*16+word*4)==expected);
            if(mask && c==7) {
                uint32_t final[]={g_eax,g_ecx,g_edi,g_ebp};assert(final[word]==expected);
            }
        }
    }
    free((void*)g_mem_base);
    puts("Native movie kernels: all 256 masks, eight column suffixes, wrapping sums, exact registers/flags and zero-mask preservation passed");
    return 0;
}
