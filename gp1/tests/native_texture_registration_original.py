#!/usr/bin/env python3
"""Compare isolated registration record bytes against hash-pinned OEM 4A1CB4."""
import argparse, hashlib, json, os, re, subprocess, tempfile
from pathlib import Path
import pefile

ROOT=Path(__file__).resolve().parents[1]
ENTRY=0x4a1cb4
PATTERN=re.compile(r'^void sub_004A1CB4\(void\) \{.*?^\}',re.M|re.S)
HOOK='    if (gp_native_engine_register_texture(eax, edx)) { esp += 4; RECOMP_RETURN(); }\n'
PREFIX=r'''
#define RECOMP_GENERATED_CODE
#include "win32hle.h"
#include "recomp_funcs.h"
#include "engine_texture_registration.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
uint32_t g_eax,g_ecx,g_edx,g_esp,g_ebx,g_esi,g_edi,g_ebp;
recomp_fp_t g_st[8];int g_fp_top;uint16_t g_fpu_cw=0x037f;
uint16_t g_seg_cs,g_seg_ds,g_seg_es,g_seg_fs,g_seg_gs,g_seg_ss;
uint32_t g_fs_base,g_gs_base,g_cur_func;
ptrdiff_t g_mem_base;
uint32_t g_icall_trace[ICALL_TRACE_SIZE],g_icall_from[ICALL_TRACE_SIZE],g_icall_trace_idx,g_icall_count;
recomp_func_t recomp_lookup(uint32_t va){(void)va;abort();}
recomp_func_t recomp_lookup_manual(uint32_t va){(void)va;return NULL;}
recomp_func_t recomp_lookup_import(uint32_t va){(void)va;return NULL;}
void recomp_dump_trace(const char *why){fprintf(stderr,"Unexpected trace: %s\n",why);abort();}
/* 4A1CB4's adjacent resource-lifetime operations are outside this record oracle. */
void sub_0047F8B8(void){abort();}
void sub_0047F888(void){esp+=4;}
void sub_00482396(void){memset(hle_ptr(eax),(int)(uint8_t)edx,ebx);esp+=4;}
'''
MAIN=r'''
static uint32_t seed=0x4a1cb4u;
static uint32_t next(void){seed=seed*1664525u+1013904223u;return seed;}
int main(int argc,char **argv){
 assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
 FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);fclose(f);
 unsigned created=0,reused=0,forced=0;
 for(unsigned trial=0;trial<8192;trial++){
  gp_engine_texture_record n[8];for(unsigned j=0;j<8;j++)for(unsigned k=0;k<72;k++)n[j].bytes[k]=(uint8_t)next();
  uint32_t count=trial%5,owner=0x600000u+(trial%4)*4u;
  gp_engine_texture_registration_input in={.owner_handle=owner,.mode_flags=(trial&1)?0x20:0,
    .force_flag=(trial%3==0)?0x1234:0};
  uint32_t descriptor=0x610000u+(trial%4)*0x100u;
  MEM32(owner)=descriptor;MEM16(descriptor-6)=10;
  for(unsigned j=0;j<8;j++)in.descriptor[j]=(uint8_t)next();
  in.descriptor[6]=(uint8_t)(trial*29u);in.descriptor[7]=(uint8_t)(trial*37u);
  memcpy(hle_ptr(descriptor),in.descriptor,8);
  unsigned match=(count && trial%3!=0)?1u+(trial%count):0u;
  for(unsigned j=1;j<=count;j++){
   uint32_t token=0x700000u+j*4u;
   if(j==match)token=owner;
   memcpy(n[j].bytes,&token,4);
  }
  memcpy(hle_ptr(0x5429e0),n,sizeof n);MEM32(0x57964c)=count;MEM8(0x5796dc)=in.mode_flags;
  gp_engine_texture_registration_result result={0};
  assert(gp_engine_texture_registration_apply(&in,n,8,&count,&result));
  eax=owner;edx=in.force_flag;ebx=0x1234;ecx=0x5678;esi=0x9abc;edi=0xdef0;ebp=0x1357;
  esp=0x740000;MEM32(esp)=RECOMP_RETADDR;g_fp_top=0;g_fpu_cw=0x037f;
  sub_004A1CB4();
  if(esp!=0x740004||MEM32(0x57964c)!=count||memcmp(hle_ptr(0x5429e0),n,sizeof n)){
   fprintf(stderr,"record mismatch trial=%u match=%u count=%u/%u index=%u\n",trial,match,count,MEM32(0x57964c),result.index);
   for(unsigned j=0;j<8*72;j++)if(((uint8_t*)hle_ptr(0x5429e0))[j]!=((uint8_t*)n)[j]){
    fprintf(stderr," byte %u OEM=%02x native=%02x\n",j,((uint8_t*)hle_ptr(0x5429e0))[j],((uint8_t*)n)[j]);break;
   }return 2;
  }
  assert(result.index==(match?match:count));
  if(result.created)created++;else reused++;
  if(in.force_flag)forced++;
 }
 printf("Original 4A1CB4: 8192 exact 72-byte record cases (%u created, %u reused, %u nonzero registration flag)\n",created,reused,forced);
 free(arena);return 0;
}
'''

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--exe',type=Path,default=ROOT/'local/oem-disc/GPOLICE.EXE')
    ap.add_argument('--sanitize',action='store_true')
    ap.add_argument('--report',type=Path)
    a=ap.parse_args()
    manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
    if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=manifest['original_sha256']:
        raise ValueError('Changed original OEM executable')
    matches=PATTERN.findall((ROOT/'generated/recomp_0104.c').read_text())
    if len(matches)!=1 or HOOK not in matches[0]:raise ValueError('Missing or duplicated original function')
    body=matches[0].replace(HOOK,'')
    if hashlib.sha256(body.encode()).hexdigest()!=manifest['resource_entry_source_sha256']['0x004A1CB4']:
        raise ValueError('Changed original registration body')
    with tempfile.TemporaryDirectory(prefix='gp-texture-registration-') as directory:
        d=Path(directory);source=d/'oracle.c';binary=d/'oracle';image=d/'image.bin'
        source.write_text(PREFIX+body+MAIN)
        image.write_bytes(pefile.PE(str(a.exe)).get_memory_mapped_image())
        command=['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
            '-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(source),
            str(ROOT/'src/render/engine_texture_registration.c'),'-lm','-o',str(binary)]
        if a.sanitize:command+=['-fsanitize=address,undefined','-fno-sanitize=shift','-fno-omit-frame-pointer']
        env=os.environ.copy()
        if a.sanitize:env.update(ASAN_OPTIONS='detect_leaks=0:abort_on_error=1',UBSAN_OPTIONS='halt_on_error=1')
        subprocess.run(command,check=True);subprocess.run([str(binary),str(image)],check=True,env=env)
    if a.report:a.report.write_text(json.dumps({'original_sha256':manifest['original_sha256'],
        'source_sha256':manifest['resource_entry_source_sha256']['0x004A1CB4'],
        'cases':8192,'sanitized':a.sanitize,'passed':True,'scope':'Untagged 4A1CB4 72-byte registration records'},indent=2)+'\n')

if __name__=='__main__':main()
