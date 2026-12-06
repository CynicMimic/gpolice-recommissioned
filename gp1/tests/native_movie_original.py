#!/usr/bin/env python3
"""Exhaustive RGB comparison against the original compiled movie table builder.

No movie file, graphics API, audio subsystem or user display is opened.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
PREFIX=r'''
#define RECOMP_GENERATED_CODE
#include "win32hle.h"
#include "recomp_funcs.h"
#include "movie_frame.h"
#include <assert.h>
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
static uint32_t bump=0x600000;
void sub_004D9004(void){g_eax=bump;assert(g_edx<=0x40000&&bump+g_edx<0x700000);bump+=g_edx;g_esp+=4;}
void sub_004D8F70(void){abort();}
'''
MAIN=r'''
int main(void){
    void *arena=calloc(1,0x900000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    MEM32(0x52a65c)=0x500000;MEM32(0x1004)=0x40;MEM32(0x100c)=32;
    g_eax=0x1000;g_esp=0x700000;MEM32(g_esp)=RECOMP_RETADDR;
    sub_004D90A0();assert(g_esp==0x700004);
    uint32_t r=MEM32(0x8018d0),b=MEM32(0x8018c8),g=MEM32(0x8018e4),clamp=MEM32(0x8018cc);
    uint8_t y[4],cb[1],cr[1],rgba[16];unsigned long compared=0;
    for(unsigned v=0;v<256;v++)for(unsigned u=0;u<256;u++)for(unsigned l=0;l<256;l+=4){
        cb[0]=(uint8_t)u;cr[0]=(uint8_t)v;for(unsigned i=0;i<4;i++)y[i]=(uint8_t)(l+i);
        assert(gp_movie_frame_rgba(y,4,cb,1,cr,1,2,2,rgba,16));
        for(unsigned i=0;i<4;i++){
            assert(rgba[i*4]==MEM8(clamp+((uint32_t)MEM8(r+v)<<8)+y[i]));
            assert(rgba[i*4+1]==MEM8(clamp+((uint32_t)MEM8(g+v*256+u)<<8)+y[i]));
            assert(rgba[i*4+2]==MEM8(clamp+((uint32_t)MEM8(b+u)<<8)+y[i]));
            assert(rgba[i*4+3]==255);compared++;
        }
    }
    memset(rgba,0xa5,sizeof rgba);uint8_t saved[16];memcpy(saved,rgba,sizeof saved);
    assert(!gp_movie_frame_rgba(y,3,cb,1,cr,1,2,2,rgba,16));assert(!memcmp(saved,rgba,16));
    assert(!gp_movie_frame_rgba(y,4,cb,1,cr,1,1,4,rgba,16));assert(!memcmp(saved,rgba,16));
    assert(!gp_movie_frame_rgba(y,4,cb,1,cr,1,2,2,rgba,15));assert(!memcmp(saved,rgba,16));
    printf("Original movie RGB8 table oracle: %lu Y/Cb/Cr combinations passed\n",compared);
    free(arena);return 0;
}
'''

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe',type=Path,required=True)
    parser.add_argument('--report',type=Path)
    parser.add_argument('--sanitize',action='store_true')
    args=parser.parse_args()
    manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
    if hashlib.sha256(args.exe.read_bytes()).hexdigest()!=manifest['original_sha256']:raise ValueError('Unknown original executable')
    functions=[]
    for path in (ROOT/'generated').glob('recomp_*.c'):
        functions+=re.findall(r'^void sub_004D90A0\(void\) \{.*?^\}',path.read_text(),re.M|re.S)
    if len(functions)!=1 or hashlib.sha256(functions[0].encode()).hexdigest()!=manifest['movie_colour_oracle_source_sha256']['0x004D90A0']:raise ValueError('Unknown original movie colour table builder')
    with tempfile.TemporaryDirectory(prefix='gp-movie-colour-') as tmp:
        tmp=Path(tmp);source=tmp/'oracle.c';binary=tmp/'oracle';source.write_text(PREFIX+functions[0]+MAIN)
        command=['cc','-std=gnu11','-O1' if args.sanitize else '-O2','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1','-ffunction-sections','-Wl,--gc-sections',
            '-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),'-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),'-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(source),str(ROOT/'src/render/movie_frame.c'),'-lm','-o',str(binary)]
        if args.sanitize:command[1:1]=['-fsanitize=address,undefined','-fno-omit-frame-pointer']
        subprocess.run(command,check=True);subprocess.run([str(binary)],check=True)
    if args.report:args.report.write_text(json.dumps({'original_sha256':manifest['original_sha256'],'original_colour_builder':'0x004D90A0','combinations':16777216,'sanitized':args.sanitize,'passed':True,'limits':'All pixel conversion combinations; decoder/timing/real-movie output acceptance is separate.'},indent=2)+'\n')

if __name__=='__main__':main()
