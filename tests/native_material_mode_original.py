#!/usr/bin/env python3
"""Differential OEM 494068 mode-selection source-slice oracle."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_textured_variants_original as geometry

ROOT = Path(__file__).resolve().parents[1]
PREFIX = geometry.PREFIX.replace('#include "engine_textured_variants.h"',
                                 '#include "engine_material_mode.h"')
SLICE_HEAD = r'''
static void original_mode_slice(void) {
 int _fpu_cmp=0;uint32_t _cf=0;int _df=1;
 uint32_t _flag_a=0,_flag_b=0,_flag_k=FK_NONE;
'''
SLICE_MIDDLE = '\nL_0049424D:\n return;\n'
SLICE_TAIL = '\n}\n'
MAIN = r'''
static uint32_t seed=0x494068;
static uint32_t rng(void){seed=seed*1664525u+1013904223u;return seed;}
int main(void){
 void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
 unsigned cases=0,fast=0,alternate=0;
 for(unsigned trial=0;trial<16384;trial++){
  gp_engine_material_mode_input in={0};
  in.capability_d9=(uint8_t)(rng()&~0x30u)|
      ((trial&1u)?0x10u:0)|((trial&2u)?0x20u:0);
  in.capability_cc=(uint8_t)(rng()&~2u)|((trial&4u)?2u:0);
  in.capability_d0=(uint8_t)(rng()&~2u)|((trial&8u)?2u:0);
  in.capability_e4=(uint8_t)(rng()&~8u)|((trial&16u)?8u:0);
  in.renderer_result_57969c=(trial&32u)?0:1+rng()%10;
  in.inputs_verified=1;
  gp_engine_material_mode_result expected;char error[128];
  assert(gp_engine_material_mode_select(&in,&expected,error,sizeof error));
  MEM8(0x5797d9)=in.capability_d9;MEM8(0x5797cc)=in.capability_cc;
  MEM8(0x5797d0)=in.capability_d0;MEM8(0x5797e4)=in.capability_e4;
  MEM32(0x57969c)=in.renderer_result_57969c;
  MEM32(0x5429b8)=rng();MEM32(0x5429bc)=rng();
  MEM32(0x5429c0)=rng();MEM32(0x5429c4)=rng();
  MEM32(0x5429c8)=rng();MEM32(0x5429cc)=rng();MEM32(0x5795b8)=rng();
  original_mode_slice();
  const uint32_t actual[]={MEM32(0x5429b8),MEM32(0x5429bc),
   MEM32(0x5429c0),MEM32(0x5429c4),MEM32(0x5429c8),
   MEM32(0x5429cc),MEM32(0x5795b8)};
  const uint32_t predicted[]={expected.primary_src,expected.primary_dst,
   expected.secondary_src,expected.secondary_dst,expected.alpha_state_id,
   expected.state21,expected.stipple_setting};
  for(unsigned i=0;i<7;i++)if(actual[i]!=predicted[i]){
   fprintf(stderr,"trial%u field%u original%u predicted%u flags%02x/%02x/%02x/%02x result%u\n",
    trial,i,actual[i],predicted[i],in.capability_d9,in.capability_cc,
    in.capability_d0,in.capability_e4,in.renderer_result_57969c);abort();
  }
  fast+=(expected.primary_src==2);alternate+=(expected.alpha_state_id==33);
  cases++;
 }
 assert(fast&&alternate);
 printf("PASS 494068 mode source slice: %u cases, %u fast-pair, %u alternate-alpha\n",
  cases,fast,alternate);
 free(arena);return 0;
}
'''


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--sanitize', action='store_true')
    args = ap.parse_args()
    manifest = json.loads((ROOT/'src/render/oem-seams.json').read_text())
    pattern = re.compile(r'^void sub_00494068\(void\) \{.*?^\}', re.M | re.S)
    found = []
    for path in (ROOT/'generated').glob('recomp_*.c'):
        found += pattern.findall(path.read_text())
    if len(found) != 1:
        raise ValueError('Expected one OEM 494068 body')
    body = re.sub(r'    \{ uint32_t native_result; if \(gp_native_session_entry\([^\n]+\n',
                  '', found[0], count=1)
    expected_hash = manifest['session_entry_source_sha256']['0x00494068']
    if hashlib.sha256(body.encode()).hexdigest() != expected_hash:
        raise ValueError('Original 494068 body changed')
    start = body.index('L_004941AF:')
    middle = body.index('L_0049424D:', start)
    fallback = body.index('L_00494834:', middle)
    end = body.index('L_00494891:', fallback)
    source_slice = (SLICE_HEAD + body[start:middle] + SLICE_MIDDLE +
                    body[fallback:end] + SLICE_TAIL)
    with tempfile.TemporaryDirectory(prefix='gp-material-mode-') as directory:
        d = Path(directory)
        source, binary = d/'oracle.c', d/'oracle'
        source.write_text(PREFIX+source_slice+MAIN)
        flags = ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] if args.sanitize else []
        includes = ['-I'+str(ROOT/'src/render'), '-I'+str(ROOT/'generated'),
                    '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
                    '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32')]
        command = ['cc', '-std=gnu11', '-O1', '-UNDEBUG', '-DRECOMP_X87_EXTENDED=1',
                   '-DRECOMP_STRICT_DISPATCH=1', *includes, str(source),
                   str(ROOT/'src/render/engine_material_mode.c'), '-lm', '-o', str(binary), *flags]
        if args.sanitize:
            command += ['-fno-sanitize=alignment']
        subprocess.run(command, check=True)
        env = os.environ | {'ASAN_OPTIONS': 'detect_leaks=0:halt_on_error=1',
                            'UBSAN_OPTIONS': 'halt_on_error=1:print_stacktrace=1'}
        subprocess.run([str(binary)], check=True, env=env)


if __name__ == '__main__':
    main()
