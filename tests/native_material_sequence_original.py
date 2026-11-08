#!/usr/bin/env python3
"""Hash-pinned OEM line -> UI -> textured material/cache sequence oracle."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import pefile
import native_textured_variants_original as geometry

ROOT = Path(__file__).resolve().parents[1]
ENTRIES = (0x49BC80, 0x495020, 0x49C778, 0x499138)
HELPER_SHA256 = '46071d8eb77ced3ab03593b0b924124e09d934dc0e88e1423292f4d60239f07f'
PREFIX = geometry.PREFIX + '''
#include "engine_material_state.h"
#include "engine_ui_material.h"
#include "engine_textured_material.h"
void sub_0047F8B8(void){eax=MEM32(eax)&~3u;++MEM16(eax-6);esp+=4;}
void sub_0047F888(void){--MEM16((MEM32(eax)&~3u)-6);esp+=4;}
static void putf(uint32_t at,float v){memcpy(hle_ptr(at),&v,4);}
'''
MAIN = r'''
static unsigned cases,events,stale_detected;
static void launch(void (*body)(void),uint32_t a,uint32_t b,uint32_t c,uint32_t d,
                   const uint32_t *args,unsigned count){
 eax=a;ebx=b;ecx=c;edx=d;esi=0x1234;edi=0x5678;ebp=0x9abc;
 esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
 for(unsigned i=0;i<count;i++)MEM32(esp+4+i*4)=args[i];
 g_fp_top=0;g_fpu_cw=0x037f;body();
 assert(esp==0x700004+4*count&&g_fp_top==0);
}
static void packet(void){
 MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
 MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
 MEM32(0x579684)=0;MEM32(0x579688)=0;
}
static void compare(const char *which,const gp_engine_material_event *e,unsigned n,
                    uint32_t word,uint32_t token){
 assert(MEM32(0x57963c)==word&&MEM32(0x579640)==token);
 assert(MEM8(0x660000)==8&&MEM8(0x660001)==8);
 unsigned actual=MEM16(0x660002);
 if(actual!=n){fprintf(stderr,"%s count %u != %u\n",which,actual,n);abort();}
 for(unsigned i=0;i<n;i++){
  uint32_t id=MEM32(0x660004+i*8),value=MEM32(0x660008+i*8);
  if(id!=e[i].id||value!=e[i].value){
   fprintf(stderr,"%s event%u (%u,%u) != (%u,%u)\n",which,i,id,value,e[i].id,e[i].value);abort();
  }
 }
 events+=n;
}
int main(int argc,char **argv){
 assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);
 g_mem_base=(ptrdiff_t)(uintptr_t)arena;
 FILE *f=fopen(argv[1],"rb");assert(f);
 assert(fread(hle_ptr(0x400000),1,0x400000,f)>0&&!ferror(f));fclose(f);
 for(unsigned t=0;t<512;t++){
  uint32_t alpha_id=t%7?27:33;
  uint32_t initial=0xaabb000au | ((t&1u)?4u:0u);
  uint32_t old_token=0x700+t,texture_token=0x900+t;
  MEM32(0x5429c8)=alpha_id;MEM32(0x5429b8)=2;MEM32(0x5429bc)=2;
  MEM32(0x5429c0)=5;MEM32(0x5429c4)=6;
  MEM32(0x57963c)=initial;MEM32(0x579640)=old_token;
  MEM32(0x579644)=0;MEM32(0x579604)=1;MEM32(0x579608)=255;
  MEM32(0x5796a0)=0;
  gp_engine_material_state state;gp_engine_material_setup setup={alpha_id,2,2,0};
  assert(gp_engine_material_begin(&state,&setup));
  assert(gp_engine_material_apply(&state,1,old_token));
  assert(gp_engine_material_apply(&state,9,2));
  assert(gp_engine_material_apply(&state,alpha_id,1));
  gp_engine_polygon_cache cache={initial,old_token};gp_engine_polygon_events line;
  packet();
  MEM32(0x53e0b8)=0x601000;MEM32(0x60100c)=0x602000;
  MEM32(0x602008)=0;MEM32(0x60200c)=0;
  MEM32(0x602018)=320;MEM32(0x60201c)=240;
  MEM32(0x5429d0)=320;MEM32(0x5429d4)=240;MEM32(0x588afc)=640;
  uint32_t line_args[2]={24,33};
  assert(gp_engine_material_line_variant(&state,&cache,0x495020,1,255,&line));
  launch(sub_00495020,20,40,120,100,line_args,2);
  compare("line",line.events,line.event_count,cache.current_state_word,
          cache.current_device_texture_token);
  gp_engine_polygon_cache stale_after_line=cache;
  packet();
  MEM32(0x600000)=0x610000;MEM16(0x610000)=64;MEM16(0x610002)=64;
  MEM16(0x610004)=0;MEM8(0x610006)=0;MEM16(0x60fffa)=0;
  MEM32(0x5429e0+0x44)=0;MEM32(0x5694d0+8)=texture_token;
  putf(0x5429e0+0x1c,64.f);putf(0x5429e0+0x20,64.f);
  putf(0x5429e0+0x24,0);putf(0x5429e0+0x28,0);
  putf(0x5694d0+0x10,128.f);putf(0x5694d0+0x14,128.f);
  gp_engine_ui_material_input ui={0};
  ui.entry=0x49c778;ui.emits_quad=1;ui.cache_word=cache.current_state_word;
  ui.bound_texture=cache.current_device_texture_token;ui.texture_binding=texture_token;
  ui.opacity_enabled=1;ui.sprite_flags=1;ui.alpha_state_id=alpha_id;
  gp_engine_ui_material_result ur;char error[256];
  assert(gp_engine_ui_material_events(&ui,&ur,error,sizeof error));
  uint32_t ui_args[4]={20,20,20,1};
  launch(sub_0049C778,0x600000,0,20,0,ui_args,4);
  assert(MEM32(0x579684)==4);
  compare("UI",(const gp_engine_material_event *)ur.events,(unsigned)ur.event_count,
          ur.cache_word,ur.bound_texture);
  cache.current_state_word=ur.cache_word;
  cache.current_device_texture_token=ur.bound_texture;
  for(size_t i=0;i<ur.event_count;i++)
   assert(gp_engine_material_apply(&state,ur.events[i].id,ur.events[i].value));
  packet();
  MEM32(0x53e000)=0x600000;MEM16(0x600000)=3;
  MEM32(0x53e020)=0x620000;MEM16(0x600504)=2;
  uint32_t rec=0x5429e0+2*72;
  MEM32(rec)=0x640000;MEM32(rec+0x44)=3;MEM8(rec+5)=0;
  MEM32(0x5694d0+3*24+8)=texture_token;
  putf(rec+0x2c,1.f/65535.f);putf(rec+0x30,1.f/65535.f);
  putf(rec+0x3c,0);putf(rec+0x40,0);
  MEM8(0x600506)=0;MEM32(0x53e01c)=128;MEM32(0x53e00c)=64;MEM32(0x53e004)=32;
  MEM32(0x525724)=0x600700;MEM32(0x600708)=460;
  MEM32(0x53e018)=0x600800;MEM16(0x60084a)=4096;
  MEM32(0x588b00)=480;MEM32(0x53e010)=0;
  for(unsigned i=0;i<3;i++){
   MEM16(0x600002+6+i*2)=i;
   MEM16(0x600008+12+i*4)=i*500;
   MEM16(0x60000a+12+i*4)=i*700;
   MEM32(0x620000+i*32)=(20+i*30)|((40+i*20)<<16);
   MEM32(0x620000+i*32+0x1a)=(100+i*100)<<16;
  }
  gp_engine_textured_material_input ti={0};
  ti.entry=0x499138;ti.polygon_count=3;ti.cache_word=cache.current_state_word;
  ti.desired_word=0;ti.bound_texture=cache.current_device_texture_token;
  ti.texture_binding=texture_token;ti.opacity_enabled=1;ti.opacity=255;
  ti.alpha_state_id=alpha_id;ti.blend_primary_src=2;ti.blend_primary_dst=2;
  ti.blend_secondary_src=5;ti.blend_secondary_dst=6;
  gp_engine_textured_material_result tr;
  assert(gp_engine_textured_material_events(&ti,&tr,error,sizeof error));
  gp_engine_textured_material_input stale=ti;
  stale.cache_word=stale_after_line.current_state_word;
  stale.bound_texture=stale_after_line.current_device_texture_token;
  gp_engine_textured_material_result wrong;
  assert(gp_engine_textured_material_events(&stale,&wrong,error,sizeof error));
  if(wrong.event_count!=tr.event_count||wrong.cache_word!=tr.cache_word||
     wrong.bound_texture!=tr.bound_texture)stale_detected++;
  else for(size_t i=0;i<tr.event_count;i++)
   if(wrong.events[i].id!=tr.events[i].id||wrong.events[i].value!=tr.events[i].value){
    stale_detected++;break;
   }
  launch(sub_00499138,0x600500,0,0,0,NULL,0);
  compare("textured",(const gp_engine_material_event *)tr.events,(unsigned)tr.event_count,
          tr.cache_word,tr.bound_texture);
  for(size_t i=0;i<tr.event_count;i++)
   assert(gp_engine_material_apply(&state,tr.events[i].id,tr.events[i].value));
  assert(state.transition_count>=line.event_count+ur.event_count+tr.event_count);
  cases++;
 }
 assert(stale_detected>0);
 printf("PASS mixed OEM material sequence: %u triples, %u events, %u stale-cache mismatches\n",
        cases,events,stale_detected);
 free(arena);return 0;
}
'''


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--exe', type=Path, default=ROOT/'local/oem-disc/GPOLICE.EXE')
    p.add_argument('--sanitize', action='store_true')
    args = p.parse_args()
    manifest = json.loads((ROOT/'src/render/oem-seams.json').read_text())
    if hashlib.sha256(args.exe.read_bytes()).hexdigest() != manifest['original_sha256']:
        raise ValueError('Original executable differs from pinned v1.19.2 SHA-256')
    spec = importlib.util.spec_from_file_location('integrator', ROOT/'scripts/integrate_native_render.py')
    integrator = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(integrator)
    found = {}
    pattern = re.compile(r'^void sub_([0-9A-F]+)\(void\) \{.*?^\}', re.M | re.S)
    for path in (ROOT/'generated').glob('recomp_*.c'):
        for match in pattern.finditer(path.read_text()):
            entry = int(match[1], 16)
            if entry not in ENTRIES:
                continue
            body = match[0].replace(integrator.hook(entry), '')
            body = body.replace(f'    gp_native_engine_require_primitive(0x{entry:08X}u);\n', '')
            body = body.replace(f'    gp_native_session_require_frame(0x{entry:08X}u);\n', '')
            expected = manifest['primitive_entry_source_sha256'].get(f'0x{entry:08X}')
            if entry == 0x49BC80:
                expected = HELPER_SHA256
            if hashlib.sha256(body.encode()).hexdigest() != expected:
                raise ValueError(f'Changed original body {entry:08X}')
            if entry in found:
                raise ValueError(f'Duplicate original body {entry:08X}')
            found[entry] = body
    if set(found) != set(ENTRIES):
        raise ValueError(f'Missing original bodies: {set(ENTRIES)-set(found)}')
    import pefile as _pefile
    with tempfile.TemporaryDirectory(prefix='gp-material-sequence-') as directory:
        d = Path(directory)
        source, binary, image = d/'oracle.c', d/'oracle', d/'image.bin'
        source.write_text(PREFIX+'\n'.join(found[e] for e in ENTRIES)+MAIN)
        image.write_bytes(_pefile.PE(str(args.exe)).get_memory_mapped_image())
        flags = ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] if args.sanitize else []
        includes = ['-I'+str(ROOT/'src/render'), '-I'+str(ROOT/'generated'),
                    '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
                    '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32')]
        objects = []
        for name in ('engine_material_state', 'engine_ui_material', 'engine_textured_material'):
            obj = d/(name+'.o')
            subprocess.run(['cc', '-std=c11', '-O1', '-UNDEBUG', *includes, *flags,
                            '-c', str(ROOT/'src/render'/f'{name}.c'), '-o', str(obj)], check=True)
            objects.append(str(obj))
        command = ['cc', '-std=gnu11', '-O1', '-UNDEBUG', '-DRECOMP_X87_EXTENDED=1',
                   '-DRECOMP_STRICT_DISPATCH=1', *includes, str(source), *objects,
                   '-lm', '-o', str(binary), *flags]
        if args.sanitize:
            command += ['-fno-sanitize=alignment']
        subprocess.run(command, check=True)
        env = os.environ | {'ASAN_OPTIONS': 'detect_leaks=0:halt_on_error=1',
                            'UBSAN_OPTIONS': 'halt_on_error=1:print_stacktrace=1'}
        subprocess.run([str(binary), str(image)], check=True, env=env)


if __name__ == '__main__':
    main()
