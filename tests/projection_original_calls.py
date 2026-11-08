#!/usr/bin/env python3
"""Exercise the real lifted OEM camera and projection call chain in isolation.

Only display capability and arena-allocation callbacks are fixture substitutes.
The original camera setup, viewport builder, projection matrix and normalization
functions execute as their compiled C bodies. No game/display/audio is launched.
"""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import tempfile
import pefile

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('projection_integrator',ROOT/'scripts/integrate_projection.py')
projection=importlib.util.module_from_spec(spec);spec.loader.exec_module(projection)
FUNCTIONS={'0048FC04': '25ee7f07d55fc569b72dc47d2c34fb5840fbdb982431f3c6662d85ab2f374f50', '0048FC3C': '113babc1d65f29c9f73694a68d47532f1940a2a549b9880ef37f8db99b379230', '0048F494': '2b6bdaecc5b18a7fafe333bf08dd0d69c2bf12d74a376ac67c985bc0d6f116b5', '004902C0': 'c65e5f890f382b0cc5b8dd4ad91bdd1dcf854d17ce9535690b2cfec3c274dd46', '004821E8': '71b0ea959e1ba6f03593cbd0faa42bb11bd02bd55d1a7c9c303cee079f30dade', '00482000': '266e22b74febf5def0c479818901a061804e648171d276bcf4571a1f2b14797c', '004822B0': 'c768e91e1aa17c0164b085f7281addd27cce7469cbbff9126c8bd393549676ff', '00458E10': 'ea0923d28bb72fb91a83ac54d771123fc179813180643ba6b0dba1e3a5cc00b1', '004C330C': '1a44fdf240b99c2272e33789345b5d44b684929e5ad885a9ef28c29ef01c5c35', '004C17E0': '55ef0167f6f020e2812423cddab32684b454007a0fbaccde5888c5dfb7bfb206', '004C2360': '752761ae63abd18f499c16bd7c16de1966fb2cb548067e630b7fecf9aeac83d6', '004C2220': '25d9ce262dbf59c00b01a25e0bb5eecfde64f0413b082802426ff7c903c227a7', '00492610': '489d50065455bb41aa121ed390add20a74c56896065fbf02e4da8309a4980658', '004C6D00': '35204078f36ac4a811eb9c00c425ea14ceae029d1af0916f078ef12f6d6ff9c0'}

PREFIX=r'''
#define RECOMP_GENERATED_CODE
#include "win32hle.h"
#include "projection.h"
#include "camera_tools_math.h"
#include "recomp_funcs.h"
#include <assert.h>
uint32_t g_eax,g_ecx,g_edx,g_esp,g_ebx,g_esi,g_edi,g_ebp;
recomp_fp_t g_st[8];int g_fp_top;uint16_t g_fpu_cw=0x037f;
uint16_t g_seg_cs,g_seg_ds,g_seg_es,g_seg_fs,g_seg_gs,g_seg_ss;
uint32_t g_fs_base,g_gs_base,g_cur_func;
ptrdiff_t g_mem_base;
uint32_t g_icall_trace[ICALL_TRACE_SIZE],g_icall_from[ICALL_TRACE_SIZE],g_icall_trace_idx,g_icall_count;
static void capabilities(void){MEM32(g_eax+4)=0;g_esp+=4;}
recomp_func_t recomp_lookup(uint32_t va){assert(va==0x700000);return capabilities;}
recomp_func_t recomp_lookup_manual(uint32_t va){(void)va;return NULL;}
recomp_func_t recomp_lookup_import(uint32_t va){(void)va;return NULL;}
void recomp_dump_trace(const char *why){fprintf(stderr,"Unexpected trace: %s\n",why);abort();}
/* Fixture allocation: the downstream camera/projection code is original. */
void sub_004C1EC0(void){assert(g_eax==0x80000);g_eax=0x680000;g_esp+=4;}
void sub_00492004(void){abort();}
void sub_00492CD0(void){abort();}
void sub_004D5254(void){abort();}
void sub_004D4920(void){abort();}
'''

MAIN=r'''
static unsigned initialized;
static void rebuild(void) {
    uint32_t before=g_esp;PUSH32(g_esp,RECOMP_RETADDR);sub_00458E10();assert(g_esp==before);
    unsigned w=MEM32(0x531938),h=MEM32(0x53193c),focal=MEM32(0x541d28);
    assert((int32_t)MEM32(0x531878)==-(int)(w/2));
    assert((int32_t)MEM32(0x531878+4)==-(int)(h/2));
    assert(MEM32(0x531878+8)==w/2 && MEM32(0x531878+0xc)==h/2);
    /* The original viewport clips inclusive right/bottom edges to size-1. */
    assert(MEM32(0x531878+0x30)==0 && MEM32(0x531878+0x34)==0);
    assert(MEM32(0x531878+0x38)==w-1 && MEM32(0x531878+0x3c)==h-1);
    unsigned minimum=(w<h?w:h)-1;
    assert(MEM16(0x531878+0x58)==(uint16_t)((minimum<<14)/(2*focal)));
}
static void setup(unsigned w,unsigned h,int hor,unsigned scale) {
    assert(gp_projection_configure(hor,scale));
    MEM32(0x531938)=w;MEM32(0x53193c)=h;
    MEM32(0x53e0b8)=0x610000;MEM32(0x610004)=0x610100;
    MEM32(0x610100)=w;MEM32(0x610104)=h;MEM32(0x610108)=8;
    MEM32(0x52571c)=1;MEM32(0x5255e8)=0x700000;
    g_esp=0xb00000;g_eax=w*230/320;g_edx=0xabcdef;g_ecx=195000;g_ebx=1;
    g_esi=0x1234;g_edi=0x5678;g_ebp=0x9abc;
    unsigned original=g_eax,expected=gp_projection_focal(original,w,h,hor,scale);
    /* Original469F5B input integration; world helper changes separate ECX and
     * distance stack arguments. Camera init itself retains RET8 ownership. */
    g_edx=gp_projection_adjust_focal(g_eax);g_eax=0x80000;
    PUSH32(g_esp,195000);PUSH32(g_esp,175000);PUSH32(g_esp,RECOMP_RETADDR);
    sub_00492610();assert(g_esp==0xb00000);
    assert(g_esi==0x1234 && g_edi==0x5678 && g_ebp==0x9abc);
    assert(MEM32(0x525724)==0x541d20 && MEM32(0x541d28)==expected);
    assert(MEM32(0x541d5c)==195000 && MEM32(0x53dff4)==195000 && MEM32(0x53dff0)==175000);
    rebuild();++initialized;
}
int main(int argc,char **argv) {
    assert(argc==2);void *arena=calloc(1,0xc00000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x445000,f)>0);assert(!ferror(f));fclose(f);
    setup(640,480,0,100);uint8_t reference[0x98];memcpy(reference,hle_ptr(0x531878),sizeof reference);
    setup(640,480,1,100);assert(!memcmp(reference,hle_ptr(0x531878),sizeof reference));
    setup(640,480,0,125);assert(!memcmp(reference,hle_ptr(0x531878),sizeof reference));
    setup(640,480,1,125);assert(MEM32(0x541d28)==368);
    assert(memcmp(reference,hle_ptr(0x531878),sizeof reference));
    /* Explicit numpad90-degree override uses its own chosen focal and the same
     * original rebuild. It must not be scaled a second time. */
    uint64_t setups=gp_projection_diagnostics().setup_calls;
    MEM32(0x541d28)=gp_camera_focal(640,8);rebuild();assert(MEM32(0x541d28)==320);
    assert(gp_projection_diagnostics().setup_calls==setups);
    setup(640,480,1,125);assert(MEM32(0x541d28)==368);
    setup(3200,2000,1,100);assert(MEM32(0x541d28)==1917);
    setup(3200,2000,1,125);assert(MEM32(0x541d28)==1533);
    setup(1920,1080,1,100);setup(8192,4320,1,150);
    setup(640,480,0,100);assert(!memcmp(reference,hle_ptr(0x531878),sizeof reference));
    printf("Original camera/projection call chain: %u setups plus numpad override/rebuild passed\n",initialized);
    free(arena);return 0;
}
'''

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--exe',type=Path,required=True)
    parser.add_argument('--generated',type=Path,default=ROOT/'generated');parser.add_argument('--report',type=Path)
    args=parser.parse_args();projection.verify(args.exe)
    found={}
    for path in args.generated.glob('recomp_*.c'):
        source=path.read_text()
        for name,expected in FUNCTIONS.items():
            start=source.find(f'void sub_{name}(void) {{')
            if start<0:continue
            end=source.find('\nvoid sub_',start+1);body=source[start:end if end>=0 else len(source)]
            if hashlib.sha256(body.encode()).hexdigest()!=expected:raise ValueError('Changed original generated function '+name)
            if name in found:raise ValueError('Duplicate original function '+name)
            found[name]=body
    if set(found)!=set(FUNCTIONS):raise ValueError('Missing original projection function')
    with tempfile.TemporaryDirectory(prefix='gpolice-original-projection-') as directory:
        directory=Path(directory);source=directory/'fixture.c';binary=directory/'fixture';data=directory/'image.bin'
        source.write_text(PREFIX+'\n'.join(found[name] for name in FUNCTIONS)+MAIN)
        pe=pefile.PE(str(args.exe));data.write_bytes(pe.get_memory_mapped_image())
        subprocess.run(['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
            '-I'+str(ROOT/'src'),'-I'+str(args.generated),'-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(source),str(ROOT/'src/projection.c'),'-lm','-o',str(binary)],check=True)
        result=subprocess.run([str(binary),str(data)],capture_output=True,text=True)
        print(result.stdout,end='');print(result.stderr,end='');result.check_returncode()
    if args.report:args.report.write_text(json.dumps({'original_sha256':projection.SHA,'functions':FUNCTIONS,
        'result':'passed','setups':10,'numpad_override_rebuilt':True,
        'scope':'Private original C call-chain fixture; no game, backend pixels or high-resolution gameplay proof.'},indent=2)+'\n')
if __name__=='__main__':main()
