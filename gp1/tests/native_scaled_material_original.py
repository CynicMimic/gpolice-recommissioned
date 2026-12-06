#!/usr/bin/env python3
"""Compare scaled-image material packets and caches with pinned OEM bodies."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import pefile
import native_render_line_original as oracle
import native_quad_family_scaled_original as scaled

ROOT=Path(__file__).resolve().parents[1]
ENTRIES=(0x49d0b4,0x49da44)
PREFIX=scaled.PREFIX+'\n#include "engine_scaled_material.h"\n'
MAIN=r'''
static uint32_t rng=0x49da44;
static uint32_t next(void){rng=rng*1664525u+1013904223u;return rng;}
static void (*const bodies[])(void)={sub_0049D0B4,sub_0049DA44};
int main(int argc,char **argv){
 assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
 FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);fclose(f);
 unsigned cases=0,events=0,empty=0,bottom=0;char error[256];
 for(unsigned family=0;family<2;++family)for(unsigned trial=0;trial<4096;++trial){
  uint32_t entry=family?0x49da44:0x49d0b4;
  gp_engine_scaled_quad image={.source_x=5,.source_y=6,.source_width=24,.source_height=18,
    .x=(int)(next()%130)-30,.y=(int)(next()%110)-30,
    .width=(int)(20+next()%25),.height=(int)(18+next()%20),
    .orientation=(trial&31u)|((trial&32u)?256u:0u),.top_rgb=0x128ad4,.bottom_rgb=0xe43791};
  gp_engine_rect viewport={5,7,80,60};gp_engine_quad_result geometry;
  unsigned flags=trial&255u,opacity=(trial/3u)&1u,keyed=(trial/7u)&1u;
  assert(gp_engine_decode_scaled_quad(entry,&image,&viewport,64,64,flags,opacity,keyed,&geometry,error,sizeof error));
  uint32_t binding=0x1234+(trial&3u),prior=(trial&1u)?binding:0x5678;
  uint32_t cache=(next()&0x00ff00ffu);uint32_t alpha_id=trial%13?27:33;
  gp_engine_scaled_material_input in={.entry=entry,.emits_quad=geometry.face.vertex_count!=0,
    .cache_word=cache,.bound_texture=prior,.texture_binding=binding,.resource_flags6=flags,
    .opacity_enabled=opacity,.orientation=image.orientation,.alpha_capability=keyed,.alpha_state_id=alpha_id};
  gp_engine_scaled_material_result native;
  assert(gp_engine_scaled_material_events(&in,&native,error,sizeof error));
  MEM32(0x53e0b8)=0x601000;MEM32(0x60100c)=0x602000;
  MEM32(0x602008)=viewport.x;MEM32(0x60200c)=viewport.y;
  MEM32(0x602018)=viewport.width;MEM32(0x60201c)=viewport.height;
  MEM32(0x600000)=0x610000|(trial&1u);
  MEM16(0x610000)=64;MEM16(0x610002)=64;MEM16(0x610004)=0;MEM8(0x610006)=flags;
  MEM16(0x60fffa)=0;memset(hle_ptr(0x5429e0),0,72);
  real_float(0x5429e0+28,64);real_float(0x5429e0+32,64);
  real_float(0x5429e0+60,.25f);real_float(0x5429e0+64,.25f);
  real_float(0x5694d0+16,256);real_float(0x5694d0+20,256);
  MEM32(0x5694d0+8)=binding;
  MEM32(0x579604)=opacity;MEM32(0x5796a0)=keyed;MEM32(0x5429c8)=alpha_id;
  MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
  MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
  MEM32(0x579684)=0;MEM32(0x579688)=0;MEM32(0x579640)=prior;
  MEM32(0x57963c)=cache;g_fp_top=0;g_fpu_cw=0x037f;pins=unpins=0;
  eax=0x600000;edx=image.source_x;ebx=image.source_y;ecx=image.source_width;
  esi=0x1234;edi=0x5678;ebp=0x9abc;esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
  MEM32(esp+4)=image.source_height;MEM32(esp+8)=image.x;MEM32(esp+12)=image.y;
  MEM32(esp+16)=image.width;MEM32(esp+20)=image.height;MEM32(esp+24)=image.orientation;
  if(family){MEM32(esp+28)=0xdeadbeef;MEM32(esp+32)=image.top_rgb;MEM32(esp+36)=image.bottom_rgb;}
  bodies[family]();
  assert(esp==0x700000+(family?40:28)&&esi==0x1234&&edi==0x5678&&ebp==0x9abc);
  if(MEM32(0x579640)!=native.bound_texture||MEM32(0x57963c)!=native.cache_word){
    fprintf(stderr,"cache family%u trial%u draw%d flags%x orientation%x original %x/%x native %x/%x\n",
      family,trial,in.emits_quad,flags,image.orientation,MEM32(0x57963c),MEM32(0x579640),native.cache_word,native.bound_texture);return 2;}
  if(MEM32(0x579684)!=geometry.face.vertex_count){
    fprintf(stderr,"draw family%u trial%u expected%zu got%u\n",family,trial,geometry.face.vertex_count,MEM32(0x579684));return 3;}
  if(!in.emits_quad){++empty;assert(native.event_count==0);}
  else{
    uint32_t p=0x660000;assert(MEM8(p)==8&&MEM8(p+1)==8);
    unsigned n=MEM16(p+2);if(n!=native.event_count){
      fprintf(stderr,"count family%u trial%u original%u native%zu\n",family,trial,n,native.event_count);return 4;}
    for(unsigned i=0;i<n;++i){uint32_t id=MEM32(p+4+i*8),value=MEM32(p+8+i*8);
      if(id!=native.events[i].id||value!=native.events[i].value){
        fprintf(stderr,"event family%u trial%u i%u original(%u,%u) native(%u,%u)\n",
          family,trial,i,id,value,native.events[i].id,native.events[i].value);return 5;}}
    events+=n;
  }
  if(image.y+image.height>viewport.height)++bottom;
  ++cases;
 }
 assert(empty&&bottom);printf("PASS scaled material: %u OEM cases, %u ordered events, %u no-draw, %u bottom clipped\n",cases,events,empty,bottom);
 free(arena);return 0;
}
'''
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--exe',type=Path,required=True)
    p.add_argument('--sanitize',action='store_true');p.add_argument('--report',type=Path);a=p.parse_args()
    manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
    if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=manifest['original_sha256']:raise ValueError('Changed original OEM')
    found={}
    for path in (ROOT/'generated').glob('recomp_*.c'):
        for match in oracle.PATTERN.finditer(path.read_text()):
            entry=int(match[1],16)
            if entry not in ENTRIES:continue
            body=match[0].replace(f'    gp_native_session_require_frame(0x{entry:08X}u);\n','').replace(f'    gp_native_engine_require_primitive(0x{entry:08X}u);\n','')
            if hashlib.sha256(body.encode()).hexdigest()!=manifest['primitive_entry_source_sha256'][f'0x{entry:08X}']:raise ValueError('Changed original scaled body')
            if entry in found:raise ValueError('Duplicate scaled body')
            found[entry]=body
    if set(found)!=set(ENTRIES):raise ValueError('Missing scaled body')
    with tempfile.TemporaryDirectory(prefix='gp-scaled-material-') as directory:
        d=Path(directory);source=d/'oracle.c';binary=d/'oracle';image=d/'image.bin'
        source.write_text(PREFIX+''.join(found[e] for e in ENTRIES)+MAIN)
        image.write_bytes(pefile.PE(str(a.exe)).get_memory_mapped_image())
        command=['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
            '-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(source),
            str(ROOT/'src/render/engine_scaled_material.c'),str(ROOT/'src/render/engine_quad_family.c'),'-lm','-o',str(binary)]
        if a.sanitize:command+=['-fsanitize=address,undefined','-fno-sanitize=shift','-fno-omit-frame-pointer']
        environment=os.environ.copy()
        if a.sanitize:environment.update(ASAN_OPTIONS='detect_leaks=0:abort_on_error=1',UBSAN_OPTIONS='halt_on_error=1')
        subprocess.run(command,check=True);subprocess.run([str(binary),str(image)],check=True,env=environment)
    if a.report:a.report.write_text(json.dumps({'original_sha256':manifest['original_sha256'],'cases':8192,'sanitized':a.sanitize,'passed':True,'scope':'Original ordered scaled UI material commands and both cache words, clipping/no-draw'},indent=2)+'\n')
if __name__=='__main__':main()
