#!/usr/bin/env python3
"""Differential original 4A09D0 command/cache initializer oracle."""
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
BODY_SHA256 = '104bfe26959083a1aae0c31c17f1acbde67d2f863c3cce41f56836988c2e73c9'
PREFIX = geometry.PREFIX.replace('#include "engine_textured_variants.h"',
                                 '#include "engine_material_initial.h"')
MAIN = r'''
static uint32_t seed=0x4a09d0;
static uint32_t rng(void){seed=seed*1664525u+1013904223u;return seed;}
int main(void){
 void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
 unsigned cases=0;
 for(unsigned trial=0;trial<8192;trial++){
  gp_engine_initial_input in={0};
  in.state610=trial&1u;in.state628=(trial>>1)&1u;
  in.state21=rng();in.stipple_setting=trial%3;
  in.alpha_state_id=trial%7?27:33;in.blend_mode=(trial/3)%8;
  in.primary_src=2;in.primary_dst=2;in.secondary_src=5;in.secondary_dst=6;
  in.state60c=(trial>>2)&1u;in.state618=trial%4;
  in.value624=rng();in.state638=trial%5;
  gp_engine_initial_result native;char error[128];
  assert(gp_engine_material_initial(&in,&native,error,sizeof error));
  assert(native.event_count==18);
  MEM32(0x579610)=in.state610;MEM32(0x579628)=in.state628;
  MEM32(0x5429cc)=in.state21;MEM32(0x5795b8)=in.stipple_setting;
  MEM32(0x5429c8)=in.alpha_state_id;MEM32(0x579600)=in.blend_mode;
  MEM32(0x5429b8)=in.primary_src;MEM32(0x5429bc)=in.primary_dst;
  MEM32(0x5429c0)=in.secondary_src;MEM32(0x5429c4)=in.secondary_dst;
  MEM32(0x57960c)=in.state60c;MEM32(0x579618)=in.state618;
  MEM32(0x579624)=in.value624;MEM32(0x579638)=in.state638;
  MEM32(0x57963c)=rng();MEM32(0x579640)=rng();
  MEM32(0x579644)=rng();MEM32(0x579648)=rng();
  MEM32(0x57968c)=0x660000;memset(hle_ptr(0x660000),0xcc,256);
  eax=0x12345678;ebx=0x23456789;ecx=0x3456789a;edx=0x456789ab;
  esi=0x56789abc;edi=0x6789abcd;ebp=0x789abcde;
  esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
  sub_004A09D0();assert(esp==0x700004);
  if(MEM32(0x57963c)!=native.current_cache_word||
     MEM32(0x579644)!=native.desired_cache_word||
     MEM32(0x579640)!=native.current_texture_token||
     MEM32(0x579648)!=native.desired_texture_token){
   fprintf(stderr,"trial%u cache OEM %08x/%08x/%08x/%08x native %08x/%08x/%08x/%08x\n",
    trial,MEM32(0x57963c),MEM32(0x579644),MEM32(0x579640),MEM32(0x579648),
    native.current_cache_word,native.desired_cache_word,
    native.current_texture_token,native.desired_texture_token);abort();
  }
  assert(MEM8(0x660000)==8&&MEM8(0x660001)==8&&MEM16(0x660002)==18);
  assert(MEM32(0x57968c)==0x660000+4+18*8);
  for(unsigned i=0;i<18;i++){
   uint32_t id=MEM32(0x660004+i*8),value=MEM32(0x660008+i*8);
   if(id!=native.events[i].id||value!=native.events[i].value){
    fprintf(stderr,"trial%u event%u OEM(%u,%u) native(%u,%u)\n",trial,i,
      id,value,native.events[i].id,native.events[i].value);abort();
   }
  }
  cases++;
 }
 printf("PASS 4A09D0 initial material: %u cases, %u ordered events, cache/token parity\n",
  cases,cases*18);
 free(arena);return 0;
}
'''


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--sanitize', action='store_true')
    args = ap.parse_args()
    manifest = json.loads((ROOT/'src/render/oem-seams.json').read_text())
    assert len(manifest['original_sha256']) == 64
    pattern = re.compile(r'^void sub_004A09D0\(void\) \{.*?^\}', re.M | re.S)
    found = []
    for path in (ROOT/'generated').glob('recomp_*.c'):
        found += pattern.findall(path.read_text())
    if len(found) != 1 or hashlib.sha256(found[0].encode()).hexdigest() != BODY_SHA256:
        raise ValueError('Original 4A09D0 body changed or duplicated')
    with tempfile.TemporaryDirectory(prefix='gp-material-initial-') as directory:
        d = Path(directory)
        source, binary = d/'oracle.c', d/'oracle'
        source.write_text(PREFIX+found[0]+MAIN)
        flags = ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] if args.sanitize else []
        includes = ['-I'+str(ROOT/'src/render'), '-I'+str(ROOT/'generated'),
                    '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
                    '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32')]
        command = ['cc', '-std=gnu11', '-O1', '-UNDEBUG', '-DRECOMP_X87_EXTENDED=1',
                   '-DRECOMP_STRICT_DISPATCH=1', *includes, str(source),
                   str(ROOT/'src/render/engine_material_initial.c'), '-lm', '-o', str(binary), *flags]
        if args.sanitize:
            command += ['-fno-sanitize=alignment']
        subprocess.run(command, check=True)
        env = os.environ | {'ASAN_OPTIONS': 'detect_leaks=0:halt_on_error=1',
                            'UBSAN_OPTIONS': 'halt_on_error=1:print_stacktrace=1'}
        subprocess.run([str(binary)], check=True, env=env)


if __name__ == '__main__':
    main()
