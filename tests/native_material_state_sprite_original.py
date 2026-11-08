#!/usr/bin/env python3
"""Hash-pinned original 49E9F0 sprite packet/cache differential."""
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
ENTRY=0x0049E9F0
PREFIX=oracle.PREFIX.split('void sub_004A0D08')[0].replace(
    '#include "engine_line_variants.h"','#include "engine_material_state.h"')+r'''
void sub_004A0D08(void){abort();}void sub_004A08B8(void){abort();}
void sub_0047F8B8(void){abort();}
void sub_0047F888(void){--MEM16(MEM32(eax)-6);esp+=4;}
static void set_float(uint32_t at,float value){memcpy(hle_ptr(at),&value,4);}
'''
MAIN=r'''
static uint32_t seed=0x49e9f0;
static uint32_t next(void){seed=seed*1664525u+1013904223u;return seed;}
int main(int argc,char **argv){
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);assert(!ferror(f));fclose(f);
    unsigned compared=0,total_events=0;
    for(unsigned trial=0;trial<2048;trial++){
        uint32_t initial_word=0xA5B60000u | ((trial&1)?2u:0u) |
            ((trial&2)?8u:0u) | ((trial&4)?4u:0u);
        uint32_t requested_token=0x12345678u;
        uint32_t initial_token=(trial&8)?requested_token:0x89abcdefu;
        uint32_t opacity=(trial>>4)&1,alpha=(trial&32)?255u:128u;
        uint32_t red=255,green=255,blue=255;
        if(trial%64==0){red=0x1f0;green=0x200;blue=0x300;}
        if(trial%64==1){red=0x10000;green=0x100;blue=0x100;alpha=0x100;}
        uint32_t key_flag=(trial>>6)&1,key_option=(trial>>7)&1;
        uint32_t mode=(trial&256)?33u:27u;
        MEM32(0x53e0b8)=0x601000;MEM32(0x60100c)=0x602000;
        MEM32(0x602008)=0;MEM32(0x60200c)=0;
        MEM32(0x602018)=640;MEM32(0x60201c)=480;
        MEM32(0x600000)=0x610000;MEM16(0x610000)=64;MEM16(0x610002)=64;
        MEM16(0x610004)=0;MEM8(0x610006)=key_flag;
        MEM32(0x610008)=0;MEM16(0x60fffa)=0;
        memset(hle_ptr(0x5429e0),0,72);
        MEM32(0x5694d0+8)=requested_token;
        set_float(0x5694d0+16,64);set_float(0x5694d0+20,64);
        MEM32(0x579604)=opacity;MEM32(0x5796a0)=key_option;
        MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
        MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
        MEM32(0x579684)=0;MEM32(0x579688)=0;
        MEM32(0x57963c)=initial_word;MEM32(0x579640)=initial_token;
        MEM32(0x5429c8)=mode;g_fp_top=0;
        eax=0x600000;edx=0;ebx=0;ecx=16;
        esi=0x11223344;edi=0x22334455;ebp=0x33445566;
        esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
        MEM32(esp+4)=16;MEM32(esp+8)=10;MEM32(esp+12)=10;
        MEM32(esp+16)=20;MEM32(esp+20)=20;
        MEM32(esp+24)=red;MEM32(esp+28)=green;MEM32(esp+32)=blue;MEM32(esp+36)=alpha;
        sub_0049E9F0();
        assert(esp==0x700028 && esi==0x11223344 && edi==0x22334455 && ebp==0x33445566);
        assert(MEM32(0x579684)==4 && !MEM16(0x60fffa));
        uint32_t packed=(alpha<<24)|(red<<16)|(green<<8)|blue;
        for(unsigned vertex=0;vertex<4;++vertex)
            assert(MEM32(0x650010+vertex*32)==packed);
        gp_engine_material_state state;
        gp_engine_material_setup setup={mode,5,6,0};
        gp_engine_polygon_cache cache={initial_word,initial_token};
        gp_engine_polygon_events result;
        assert(gp_engine_material_begin(&state,&setup));
        assert(gp_engine_material_sprite_49e9f0(&state,&cache,requested_token,
            opacity,alpha,key_flag,key_option,&result));
        if(cache.current_state_word!=MEM32(0x57963c) ||
           cache.current_device_texture_token!=MEM32(0x579640) ||
           result.event_count!=MEM16(0x660002)){
            fprintf(stderr,"Mismatch trial=%u packet=%u/%u cache=%08x/%08x token=%08x/%08x\n",
                trial,result.event_count,MEM16(0x660002),cache.current_state_word,MEM32(0x57963c),
                cache.current_device_texture_token,MEM32(0x579640));abort();
        }
        for(unsigned i=0;i<result.event_count;i++){
            uint32_t at=0x660004+i*8;
            assert(result.events[i].id==MEM32(at) && result.events[i].value==MEM32(at+4));
        }
        total_events+=result.event_count;++compared;
    }
    printf("Original 49E9F0 sprite material: %u reached cases, %u ordered events; both cache words match\n",compared,total_events);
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
    found=[]
    for path in (ROOT/'generated').glob('recomp_*.c'):
        for match in oracle.PATTERN.finditer(path.read_text()):
            if int(match[1],16)!=ENTRY:continue
            body=match[0].replace(renderer.hook(ENTRY),'')
            body=body.replace('    gp_native_session_require_frame(0x0049E9F0u);\n','')
            body=body.replace('    gp_native_engine_require_primitive(0x0049E9F0u);\n','')
            pin=manifest['primitive_entry_source_sha256']['0x0049E9F0']
            if hashlib.sha256(body.encode()).hexdigest()!=pin:
                raise ValueError('Changed original sprite body')
            found.append(body)
    if len(found)!=1:raise ValueError('Missing or duplicated original sprite body')
    with tempfile.TemporaryDirectory(prefix='gp-sprite-material-oracle-') as d:
        p=Path(d);source=p/'oracle.c';binary=p/'oracle';image=p/'image.bin'
        source.write_text(PREFIX+found[0]+MAIN)
        image.write_bytes(pefile.PE(str(args.exe)).get_memory_mapped_image())
        san=['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if args.sanitize else []
        includes=['-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),
                  '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
                  '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32')]
        obj=p/'engine_material_state.o'
        subprocess.run(['cc','-std=c11','-O1','-UNDEBUG',*includes,*san,'-c',
            str(ROOT/'src/render/engine_material_state.c'),'-o',str(obj)],check=True)
        cmd=['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1',
            '-DRECOMP_STRICT_DISPATCH=1',*includes,str(source),str(obj),'-lm',
            '-o',str(binary),*san]
        if args.sanitize:cmd+=['-fno-sanitize=alignment']
        subprocess.run(cmd,check=True)
        run=subprocess.run([str(binary),str(image)],capture_output=True,text=True,
            env=os.environ|{'ASAN_OPTIONS':'detect_leaks=0:halt_on_error=1:abort_on_error=1',
                            'UBSAN_OPTIONS':'halt_on_error=1:print_stacktrace=1'})
        print(run.stdout,end='');print(run.stderr,end='');run.check_returncode()

if __name__=='__main__':main()
