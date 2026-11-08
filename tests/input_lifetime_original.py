#!/usr/bin/env python3
"""Run original and source-corrected input teardown against recycled objects."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('lifetime',ROOT/'scripts/integrate_input_lifetime.py')
lifetime=importlib.util.module_from_spec(spec);spec.loader.exec_module(lifetime)
PREFIX=r'''
#define RECOMP_GENERATED_CODE
#include "win32hle.h"
#include "recomp_funcs.h"
#include <assert.h>
uint32_t g_eax,g_ecx,g_edx,g_esp,g_ebx,g_esi,g_edi,g_ebp;
recomp_fp_t g_st[8];int g_fp_top;uint16_t g_fpu_cw=0x037f;
uint16_t g_seg_cs,g_seg_ds,g_seg_es,g_seg_fs,g_seg_gs,g_seg_ss;
uint32_t g_fs_base,g_gs_base,g_cur_func;
ptrdiff_t g_mem_base;
uint32_t g_icall_trace[ICALL_TRACE_SIZE],g_icall_from[ICALL_TRACE_SIZE],g_icall_trace_idx,g_icall_count;
static unsigned native,call_count;static uint32_t calls[16];
static void unacquire(void){assert(call_count<16);calls[call_count++]=MEM32(esp+4)|1;eax=0;esp+=8;}
static void release(void){
    uint32_t self=MEM32(esp+4);uint32_t owner=self==0x610000?0x53b8f8:self==0x611000?0x53b8fc:0x53b8f4;
    assert(MEM32(owner)==(native?0:self)); /* Detached before destructor executes. */
    assert(call_count<16);calls[call_count++]=self|2;assert(MEM32(self+4)==1);MEM32(self+4)=0;eax=0;esp+=8;
}
recomp_func_t recomp_lookup(uint32_t va){if(va==0x7e000010)return unacquire;if(va==0x7e000020)return release;fprintf(stderr,"Recycled object called: %08x\n",va);abort();}
recomp_func_t recomp_lookup_manual(uint32_t va){(void)va;return NULL;}
recomp_func_t recomp_lookup_import(uint32_t va){(void)va;return NULL;}
void recomp_dump_trace(const char *why){fprintf(stderr,"Unexpected trace: %s\n",why);abort();}
'''
MAIN=r'''
static const uint32_t entries[]={0x483398,0x4833ab,0x4834e6};
static void (*const originals[])(void)={original_00483398,original_004833AB,original_004834E6};
static void (*const corrected[])(void)={sub_00483398,sub_004833AB,sub_004834E6};
static void prepare_call(unsigned alias){
    eax=0;ebx=0x1234;ecx=0x5678;edx=0x9abc;esi=0xdef0;edi=0x2468;ebp=0x1357;esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
    if(alias){PUSH32(esp,ebx);PUSH32(esp,ecx);PUSH32(esp,edx);PUSH32(esp,esi);PUSH32(esp,ebp);if(alias==2)edx=MEM32(0x53b8f8);}
}
static void assert_abi(void){assert(esp==0x700004 && ebx==0x1234 && ecx==0x5678 && edx==0x9abc && esi==0xdef0 && edi==0x2468 && ebp==0x1357);}
int main(void){
    void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;unsigned cases=0;
    for(unsigned alias=0;alias<3;alias++){
        uint32_t reference_calls[16]={0};unsigned reference_count=0;
        for(native=0;native<=1;native++){
            memset(arena,0,0x800000);call_count=0;
            MEM32(0x53b8f8)=alias==1?0:0x610000;MEM32(0x53b8fc)=0x611000;MEM32(0x53b8f4)=0x612000;
            for(unsigned i=0;i<3;i++){MEM32(0x610000+i*4096)=0x600000;MEM32(0x610004+i*4096)=1;}
            MEM32(0x600008)=0x7e000020;MEM32(0x600020)=0x7e000010;
            prepare_call(alias);(native?corrected:originals)[alias]();assert_abi();
            if(!native){reference_count=call_count;memcpy(reference_calls,calls,sizeof calls);assert(MEM32(0x53b8fc)==0x611000 && MEM32(0x53b8f4)==0x612000);}
            else{
                assert(call_count==reference_count && !memcmp(reference_calls,calls,call_count*4));
                assert(!MEM32(0x53b8f8)&&!MEM32(0x53b8fc)&&!MEM32(0x53b8f4));
                /* A different interface reuses every released address. A
                 * second real WM_CLOSE teardown must not dispatch to it. */
                for(unsigned i=0;i<3;i++)MEM32(0x610000+i*4096)=0x7ff000;
                MEM32(0x7ff008)=0xdeadbeef;MEM32(0x7ff020)=0xdeadbeef;call_count=0;
                prepare_call(0);sub_00483398();assert_abi();assert(!call_count);
            }
            cases++;
        }
        printf("PASS original/corrected input owner lifecycle %08x\n",entries[alias]);
    }
    printf("PASS %u source body variants, all aliases, same first-release order/ABI and safe recycled-object close\n",cases);
    free(arena);return 0;
}
'''

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--exe',type=Path,required=True)
    p.add_argument('--generated',type=Path,default=ROOT/'generated');p.add_argument('--report',type=Path);p.add_argument('--sanitize',action='store_true');a=p.parse_args()
    if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=lifetime.EXE_SHA:raise ValueError('Unsupported original executable')
    found={};files={}
    for path in a.generated.glob('recomp_*.c'):
        for match in lifetime.PATTERN.finditer(path.read_text()):
            entry=int(match[1],16)
            if entry not in lifetime.BODY_SHA:continue
            original=match[0]
            for site in lifetime.SITES:original=original.replace(lifetime.insertion(site),'')
            if hashlib.sha256(original.encode()).hexdigest()!=lifetime.BODY_SHA[entry]:raise ValueError('Changed original lifetime body')
            if entry in found:raise ValueError('Duplicate lifetime body')
            found[entry]=original;files[path.name]=path.read_text()
    if set(found)!=set(lifetime.BODY_SHA):raise ValueError('Missing lifetime body')
    with tempfile.TemporaryDirectory(prefix='gp-input-lifetime-') as directory:
        d=Path(directory);source=d/'oracle.c';binary=d/'oracle'
        body='\n'.join(found[e].replace(f'sub_{e:08X}(void)',f'original_{e:08X}(void)')+'\n'+lifetime.change(found[e]) for e in lifetime.BODY_SHA)
        source.write_text(PREFIX+body+MAIN)
        subprocess.run(['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
            '-I'+str(a.generated),'-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),'-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),
            str(source),'-lm','-o',str(binary)]+(['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if a.sanitize else []),check=True)
        subprocess.run([str(binary)],check=True)
        generated=d/'generated';generated.mkdir()
        for name,s in files.items():(generated/name).write_text(s)
        state=lambda:{q.name:(hashlib.sha256(q.read_bytes()).hexdigest(),q.stat().st_mtime_ns) for q in generated.glob('*.c')}
        before=state();lifetime.integrate(a.exe,generated,True);assert(state()==before)
        report=lifetime.integrate(a.exe,generated);assert(report['release_owner_sites']==8)
        before=state();assert(lifetime.integrate(a.exe,generated)['files_updated']==0 and state()==before)
        q=next(generated.glob('*.c'));q.write_text(q.read_text().replace('/* 0x004833C4:', '/* 0x004833C5:',1));before=state()
        try:lifetime.integrate(a.exe,generated)
        except ValueError:assert state()==before
        else:raise AssertionError('Changed source accepted')
        for name,s in files.items():(generated/name).write_text(s)
        (generated/'recomp_unknown.c').write_text('void sub_00500000(void) {\n    RECOMP_ICALL(MEM32(eax + 0x8)); /* 0x004833C4: call dword ptr [eax + 8] */\n}\n');before=state()
        try:lifetime.integrate(a.exe,generated)
        except ValueError:assert state()==before
        else:raise AssertionError('Unknown alias accepted')
    result={'passed':True,'source_bodies':3,'guarded_release_sites':8,'original_sha256':lifetime.EXE_SHA,'first_release_order_and_abi':'identical','recycled_interface_second_close':'no stale calls','guards':['dry-run','idempotent','changed-body rejection','unknown-alias rejection'],'sanitized':a.sanitize}
    if a.report:a.report.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))
if __name__=='__main__':main()
