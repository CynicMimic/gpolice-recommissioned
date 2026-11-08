#!/usr/bin/env python3
"""Differential original-code oracle for 494A18 material packets and globals."""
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
                                 '#include "engine_material_scene.h"')
MAIN = r'''
static uint32_t seed=0x494a18;
static uint32_t rng(void){seed=seed*1664525u+1013904223u;return seed;}
static const uint32_t globals_address[]={0x57963c,0x579644,0x579600,0x579604,
 0x579608,0x57960c,0x579610,0x579618,0x579624,0x579628,0x57962c,
 0x579634,0x579638};
static void store(const gp_engine_scene_globals *g){
 const uint32_t *values=(const uint32_t *)g;
 for(unsigned i=0;i<13;i++)MEM32(globals_address[i])=values[i];
}
static void compare(const gp_engine_scene_result *r,unsigned trial){
 const uint32_t *values=(const uint32_t *)&r->after;
 for(unsigned i=0;i<13;i++)if(MEM32(globals_address[i])!=values[i]){
  fprintf(stderr,"trial%u global%08x OEM%08x projected%08x\n",trial,
   globals_address[i],MEM32(globals_address[i]),values[i]);abort();
 }
 uint32_t cursor=0x660000;
 for(unsigned p=0;p<r->packet_count;p++){
  const gp_engine_scene_packet *packet=&r->packets[p];
  if(MEM8(cursor)!=8||MEM8(cursor+1)!=8||MEM16(cursor+2)!=packet->event_count){
   fprintf(stderr,"trial%u packet%u header %u,%u,%u expected 8,8,%u\n",trial,p,
    MEM8(cursor),MEM8(cursor+1),MEM16(cursor+2),packet->event_count);abort();
  }
  for(unsigned e=0;e<packet->event_count;e++){
   uint32_t id=MEM32(cursor+4+e*8),value=MEM32(cursor+8+e*8);
   if(id!=packet->events[e].id||value!=packet->events[e].value){
    fprintf(stderr,"trial%u packet%u event%u OEM(%u,%u) projected(%u,%u)\n",
      trial,p,e,id,value,packet->events[e].id,packet->events[e].value);abort();
   }
  }
  cursor+=4+packet->event_count*8;
 }
 assert(MEM32(0x57968c)==cursor);
}
int main(void){
 void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
 unsigned cases=0,packets=0,events=0;
 for(unsigned trial=0;trial<16384;trial++){
  gp_engine_scene_input in={0};
  static const uint8_t low_flags[]={0,2,4,8,0x40,0xee,0x4e,0xa2,0x88,0xc0};
  static const uint8_t high_flags[]={0,2,4,8,0x10,0x20,0x3e,0x26};
  in.descriptor.flags0=low_flags[trial%10];
  in.descriptor.flags1=high_flags[(trial/10)%8];
  in.descriptor.mode=(trial/80)%8;
  in.descriptor.opacity_switch=rng()&1u;
  in.descriptor.opacity=trial%5?rng()%256:256+rng()%300;
  in.descriptor.state17_18=rng();in.descriptor.state4=rng();
  in.descriptor.value618=rng();in.descriptor.value624=rng();
  in.descriptor.state26=rng();in.descriptor.value62c=rng();
  in.descriptor.value634=rng();in.descriptor.value638=rng();
  in.before.cache_word=rng();in.before.desired_word=rng();
  uint32_t *initial=(uint32_t *)&in.before;
  for(unsigned i=2;i<13;i++)initial[i]=rng();
  in.device_mode=trial%3?1:2;
  in.primary_src=2;in.primary_dst=2;
  in.secondary_src=5;in.secondary_dst=6;
  gp_engine_scene_result result;char error[128];
  assert(gp_engine_material_scene_events(&in,&result,error,sizeof error));
  store(&in.before);
  MEM32(0x5429dc)=in.device_mode;
  MEM32(0x5429b8)=in.primary_src;MEM32(0x5429bc)=in.primary_dst;
  MEM32(0x5429c0)=in.secondary_src;MEM32(0x5429c4)=in.secondary_dst;
  uint32_t a=0x600500;
  memset(hle_ptr(a),0,0x44);
  MEM8(a)=in.descriptor.flags0;MEM8(a+1)=in.descriptor.flags1;
  MEM32(a+8)=in.descriptor.mode;MEM32(a+12)=in.descriptor.opacity_switch;
  MEM32(a+16)=in.descriptor.opacity;MEM32(a+20)=in.descriptor.state17_18;
  MEM32(a+24)=in.descriptor.state4;MEM32(a+32)=in.descriptor.value618;
  MEM32(a+44)=in.descriptor.value624;MEM32(a+48)=in.descriptor.state26;
  MEM32(a+52)=in.descriptor.value62c;MEM32(a+60)=in.descriptor.value634;
  MEM32(a+64)=in.descriptor.value638;
  memset(hle_ptr(0x660000),0xcc,256);
  MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x660100;
  MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
  eax=a;ebx=0x11223344;ecx=0x22334455;edx=0x33445566;
  esi=0x44556677;edi=0x55667788;ebp=0x66778899;
  esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
  sub_00494A18();
  assert(esp==0x700004);
  compare(&result,trial);
  packets+=result.packet_count;
  for(unsigned i=0;i<result.packet_count;i++)events+=result.packets[i].event_count;
  cases++;
 }
 printf("PASS 494A18 scene material: %u cases, %u packets, %u events; globals and order match\n",
  cases,packets,events);
 free(arena);return 0;
}
'''


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--sanitize', action='store_true')
    args = ap.parse_args()
    manifest = json.loads((ROOT/'src/render/oem-seams.json').read_text())
    pattern = re.compile(r'^void sub_00494A18\(void\) \{.*?^\}', re.M | re.S)
    found = []
    for path in (ROOT/'generated').glob('recomp_*.c'):
        found += pattern.findall(path.read_text())
    if len(found) != 1:
        raise ValueError('Expected one original 494A18 body')
    body = re.sub(r'    \{ uint32_t native_result; if \(gp_native_session_entry\([^\n]+\n',
                  '', found[0], count=1)
    if hashlib.sha256(body.encode()).hexdigest() != manifest['session_entry_source_sha256']['0x00494A18']:
        raise ValueError('Original 494A18 body changed')
    with tempfile.TemporaryDirectory(prefix='gp-material-scene-') as directory:
        d = Path(directory)
        source, binary = d/'oracle.c', d/'oracle'
        source.write_text(PREFIX+body+MAIN)
        flags = ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] if args.sanitize else []
        includes = ['-I'+str(ROOT/'src/render'), '-I'+str(ROOT/'generated'),
                    '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
                    '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32')]
        command = ['cc', '-std=gnu11', '-O1', '-UNDEBUG', '-DRECOMP_X87_EXTENDED=1',
                   '-DRECOMP_STRICT_DISPATCH=1', *includes, str(source),
                   str(ROOT/'src/render/engine_material_scene.c'), '-lm', '-o', str(binary), *flags]
        if args.sanitize:
            command += ['-fno-sanitize=alignment']
        subprocess.run(command, check=True)
        env = os.environ | {'ASAN_OPTIONS': 'detect_leaks=0:halt_on_error=1',
                            'UBSAN_OPTIONS': 'halt_on_error=1:print_stacktrace=1'}
        subprocess.run([str(binary)], check=True, env=env)


if __name__ == '__main__':
    main()
