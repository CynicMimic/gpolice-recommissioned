#!/usr/bin/env python3
"""Compare native world arithmetic against original lifted instruction blocks.

Uses private memory and a temporary native test executable. No game/display or
audio process is started, and original assets are read only. Original mode must
preserve registers and flags. Extended mode must preserve in-range arithmetic
register outputs, with IDIV's undefined flags deliberately excluded.
"""
import argparse
import importlib.util
from pathlib import Path
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('world_integrator',ROOT/'scripts/integrate_world_options.py')
world=importlib.util.module_from_spec(spec);spec.loader.exec_module(world)

PREFIX=r'''
#include "win32hle.h"
#include "world_options.h"
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
ptrdiff_t g_mem_base;
static uint32_t allocation=0x900000;
void *hle_alloc(uint32_t n){uint32_t at=allocation;allocation+=(n+15)&~15u;assert(allocation<0xb00000);return hle_ptr(at);}
uint32_t hle_va_bad(const void *p){(void)p;abort();}
void hle_fatal(const char *format,...){(void)format;abort();}
typedef struct {uint32_t a,b,c,d,i,s,fa,fb,k,cf;} Regs;
typedef void (*Block)(Regs *);
'''
FUNCTION=r'''
static void NAME(Regs *r) {
    uint32_t eax=r->a,ebx=r->b,ecx=r->c,edx=r->d,edi=r->i,esi=r->s,ebp=0x605000;
    uint32_t _flag_a=r->fa,_flag_b=r->fb,_flag_k=r->k,_cf=r->cf;
BLOCK
    *r=(Regs){eax,ebx,ecx,edx,edi,esi,_flag_a,_flag_b,_flag_k,_cf};
}
'''
MAIN=r'''
static uint32_t random_state=123456;
static uint32_t random32(void){random_state^=random_state<<13;random_state^=random_state>>17;return random_state^=random_state<<5;}
int main(void) {
    void *arena=calloc(1,0xc00000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    unsigned samples=0;
    for(unsigned mode=0;mode<2;++mode) {
        GPWorldOptions option={GP_WORLD_UNLIMITED,100,1048576,1,0,0};
        assert(gp_world_options_configure(mode?&option:NULL));
        MEM8(0x504fde)=4;MEM32(0x531938)=1920;MEM32(0x53193c)=1080;
        MEM32(0x600000)=175000;MEM32(0x600004)=195000;gp_world_camera(0x600000,195000);
        assert(gp_world_extended()==(int)mode);
        for(unsigned site=0;site<sizeof(originals)/sizeof(originals[0]);++site)for(unsigned n=0;n<1000;++n) {
            Regs seed={(uint32_t)((int32_t)(random32()%20000)-10000),257,511,
                (uint32_t)((int32_t)(random32()%20000)-10000),777,900,0,0,FK_TEST,0};
            /* Culling's EAX is an unsigned projection dimension. */
            if(sites[site]==0x475bd3)seed.a=random32()%20000+1;
            MEM32(0x605000+257-0x60)=337;MEM32(0x605000+257-0x3c)=337;
            MEM16(0x605000-0x34)=333;MEM16(0x605000+4)=333;MEM16(0x605000-6)=333;
            MEM32(0x800648)=10000;MEM32(0x53dfec)=20000;MEM32(0x53dfe8)=175000;
            Regs old=seed,native=seed;
            MEM32(0x53dff0)=11;MEM32(0x53dff8)=22;MEM32(0x5351c0)=33;
            originals[site](&old);
            uint32_t m0=MEM32(0x53dff0),m1=MEM32(0x53dff8),m2=MEM32(0x5351c0);
            MEM32(0x53dff0)=11;MEM32(0x53dff8)=22;MEM32(0x5351c0)=33;
            adapted[site](&native);
            if(memcmp(&old,&native,mode?6*sizeof(uint32_t):sizeof old) ||
               m0!=MEM32(0x53dff0) || m1!=MEM32(0x53dff8) || m2!=MEM32(0x5351c0)) {
                fprintf(stderr,"World arithmetic mismatch mode=%u site=%08x sample=%u\n",mode,sites[site],n);
                fprintf(stderr,"Original %u,%u,%u,%u,%u,%u; adapted %u,%u,%u,%u,%u,%u\n",
                    old.a,old.b,old.c,old.d,old.i,old.s,native.a,native.b,native.c,native.d,native.i,native.s);
                return 1;
            }
            ++samples;
        }
    }
    printf("World arithmetic differential: %u original/extended in-range block comparisons passed\n",samples);
    free(arena);return 0;
}
'''

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--exe',type=Path,required=True)
    args=parser.parse_args()
    rows=[row for row in world.replacements(args.exe) if row[3] and
          ('gp_world_divide(' in row[2] or 'gp_world_projection(' in row[2] or
           'gp_world_ratio(' in row[2] or 'gp_world_fade(' in row[2] or 'gp_product=' in row[2])]
    source=PREFIX
    for index,(_,old,new,_) in enumerate(rows):
        for label,block in [('old',old),('new',new)]:
            source+=FUNCTION.replace('NAME',f'{label}_{index}').replace('BLOCK',block)
    source+='\nstatic Block originals[]={'+','.join(f'old_{i}' for i in range(len(rows)))+'};\n'
    source+='static Block adapted[]={'+','.join(f'new_{i}' for i in range(len(rows)))+'};\n'
    source+='static unsigned sites[]={'+','.join(hex(r[0]) for r in rows)+'};\n'+MAIN
    with tempfile.TemporaryDirectory(prefix='gpolice-world-differential-') as directory:
        c=Path(directory)/'check.c';exe=Path(directory)/'check';c.write_text(source)
        subprocess.run(['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1',
            '-I'+str(ROOT/'src'),'-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(c),str(ROOT/'src/world_options.c'),'-lm','-o',str(exe)],check=True)
        subprocess.run([str(exe)],check=True)
if __name__=='__main__':main()
