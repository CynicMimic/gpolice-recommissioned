#!/usr/bin/env python3
"""Compare 496C30/496FC4 original flat-face state packets and cache words."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import tempfile

import pefile
import native_render_line_original as oracle

ROOT=Path(__file__).resolve().parents[1]
ENTRIES=(0x496c30,0x496fc4)
PREFIX=oracle.PREFIX.replace('#include "engine_line_variants.h"','#include "engine_material_state.h"')
MAIN=r'''
static uint32_t seed=0x496c30;
static uint32_t next(void){seed=seed*1664525u+1013904223u;return seed;}
static const uint32_t entries[]={0x496c30,0x496fc4};
static void (*const functions[])(void)={sub_00496C30,sub_00496FC4};
int main(int argc,char **argv){
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);assert(!ferror(f));fclose(f);
    unsigned compared=0,events=0,visible=0;
    for(unsigned family=0;family<2;family++)for(unsigned trial=0;trial<4096;trial++){
        unsigned n=3+next()%12,index=next()%256;
        MEM32(0x5429d0)=320;MEM32(0x5429d4)=240;MEM32(0x53e010)=0;
        MEM32(0x588afc)=640;MEM32(0x588b00)=480;
        MEM32(0x525724)=0x600000;MEM32(0x600008)=460;
        MEM32(0x53e018)=0x600100;MEM16(0x60014a)=4096;
        MEM32(0x53e000)=0x600200;MEM32(0x53e020)=0x620000;
        MEM32(0x600500)=0x610000;MEM8(0x600504)=index;
        for(unsigned c=0;c<3;c++)MEM8(0x5419cc+index*3+c)=(uint8_t)(next()%64);
        for(unsigned i=0;i<n;i++){
            uint32_t edge=0x610000+i*24,a=0x620000+i*32,b=0x620000+((i+1)%n)*32;
            uint32_t aa=0x630000+i*24,ab=aa+12;
            MEM32(edge)=i+1<n?edge+24:0;
            MEM32(edge+4)=a;MEM32(edge+8)=b;MEM32(edge+12)=aa;MEM32(edge+16)=ab;
            MEM32(aa+8)=next()%1048577;MEM32(ab+8)=next()%1048577;
            int16_t x=(int16_t)((int)(next()%600)-300),y=(int16_t)((int)(next()%400)-200);
            MEM32(a)=(uint16_t)x|(uint32_t)(uint16_t)y<<16;
            MEM32(a+0x1a)=(uint32_t)(uint16_t)(50+next()%900)<<16;
        }
        MEM32(0x579604)=trial%2;MEM32(0x579608)=next()%256;
        MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
        MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
        MEM32(0x579684)=0;MEM32(0x579688)=0;
        MEM32(0x579640)=trial%3?0:99;
        MEM32(0x57963c)=0xaabb0000u|(trial%4?2u:0u)|((trial%2&&trial%3)?8u:0u);
        MEM32(0x5429c8)=trial%7==0?33:27;
        uint32_t initial_word=MEM32(0x57963c),initial_token=MEM32(0x579640);
        g_fp_top=0;eax=0x600500;ebx=0x11223344;ecx=0x22334455;
        edx=0x33445566;esi=0x44556677;edi=0x55667788;ebp=0x66778899;
        esp=0x700000;MEM32(esp)=RECOMP_RETADDR;functions[family]();
        assert(esp==0x700004);
        if(MEM32(0x579684)){
            gp_engine_material_state state;
            gp_engine_material_setup setup={MEM32(0x5429c8),5,6,0};
            gp_engine_polygon_cache cache={initial_word,initial_token};
            gp_engine_polygon_events result;
            assert(gp_engine_material_begin(&state,&setup));
            assert(gp_engine_material_polygon_variant(&state,&cache,entries[family],trial%2,&result));
            assert(cache.current_state_word==MEM32(0x57963c));
            assert(cache.current_device_texture_token==MEM32(0x579640));
            assert(result.event_count==MEM16(0x660002));
            for(unsigned i=0;i<result.event_count;i++){
                uint32_t at=0x660004+i*8;
                assert(result.events[i].id==MEM32(at));
                assert(result.events[i].value==MEM32(at+4));
            }
            events+=result.event_count;visible++;
        }
        compared++;
    }
    printf("Original flat-face material: %u cases, %u emitted, %u state events; cache and packet match\n",compared,visible,events);
    free(arena);return 0;
}
'''

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--sanitize',action='store_true')
    args=ap.parse_args()
    manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
    if hashlib.sha256(args.exe.read_bytes()).hexdigest()!=manifest['original_sha256']:
        raise ValueError('Changed original OEM executable')
    spec=importlib.util.spec_from_file_location('renderer',ROOT/'scripts/integrate_native_render.py')
    renderer=importlib.util.module_from_spec(spec);spec.loader.exec_module(renderer)
    found={}
    for path in (ROOT/'generated').glob('recomp_*.c'):
        for match in oracle.PATTERN.finditer(path.read_text()):
            entry=int(match[1],16)
            if entry not in ENTRIES:continue
            body=match[0].replace(renderer.hook(entry),'')
            body=body.replace(f'    gp_native_session_require_frame(0x{entry:08X}u);\n','')
            body=body.replace(f'    gp_native_engine_require_primitive(0x{entry:08X}u);\n','')
            pin=manifest['primitive_entry_source_sha256'][f'0x{entry:08X}']
            if hashlib.sha256(body.encode()).hexdigest()!=pin or entry in found:
                raise ValueError(f'Changed or duplicated original flat-face body {entry:08X}')
            found[entry]=body
    if set(found)!=set(ENTRIES):raise ValueError('Missing original flat-face body')
    with tempfile.TemporaryDirectory(prefix='gp-flat-material-oracle-') as d:
        p=Path(d);source=p/'oracle.c';binary=p/'oracle';image=p/'image.bin'
        source.write_text(PREFIX+'\n'.join(found[e] for e in ENTRIES)+MAIN)
        image.write_bytes(pefile.PE(str(args.exe)).get_memory_mapped_image())
        san=['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if args.sanitize else []
        includes=['-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),
                  '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
                  '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32')]
        obj=p/'engine_material_state.o'
        subprocess.run(['cc','-std=c11','-O1','-UNDEBUG',*includes,*san,'-c',
                        str(ROOT/'src/render/engine_material_state.c'),'-o',str(obj)],check=True)
        command=['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1',
                 '-DRECOMP_STRICT_DISPATCH=1',*includes,str(source),str(obj),
                 '-lm','-o',str(binary),*san]
        if args.sanitize:command+=['-fno-sanitize=alignment']
        subprocess.run(command,check=True)
        run=subprocess.run([str(binary),str(image)],capture_output=True,text=True,
            env=os.environ|{'ASAN_OPTIONS':'detect_leaks=0:halt_on_error=1:abort_on_error=1',
                            'UBSAN_OPTIONS':'halt_on_error=1:print_stacktrace=1'})
        print(run.stdout,end='');print(run.stderr,end='');run.check_returncode()

if __name__=='__main__':main()
