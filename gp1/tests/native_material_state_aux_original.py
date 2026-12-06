#!/usr/bin/env python3
"""Hash-pinned original auxiliary UI material packet and cache differential."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import tempfile

import pefile
import native_render_aux_original as aux
import native_render_line_original as oracle

ROOT=Path(__file__).resolve().parents[1]
ENTRIES=(0x0049EFC8,0x004A00CC)
PREFIX=aux.PREFIX.replace('#include "engine_aux_primitives.h"',
                          '#include "engine_material_state.h"')
MAIN=r'''
static const uint32_t entries[2]={0x0049EFC8,0x004A00CC};
static void (*const functions[2])(void)={sub_0049EFC8,sub_004A00CC};
int main(int argc,char **argv){
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);assert(!ferror(f));fclose(f);
    unsigned compared=0,drawn=0,empty=0,total_events=0;
    for(unsigned family=0;family<2;family++)for(unsigned trial=0;trial<2048;trial++){
        unsigned reach=family==0?1u:(trial&1u);
        uint32_t mode=(trial&2)?33u:27u;
        uint32_t word=0xA5B60000u|((trial&8)?2u:0u)|
            ((trial&16)?8u:0u)|((trial&1024)?4u:0u);
        uint32_t token=(trial&32)?0x12345678u:0u;
        uint32_t opacity=(trial&64)?0x80000000u:0u;
        uint32_t alpha=(trial&128)?255u:128u;
        uint32_t x=10,y=10,width=20,height=20;
        if(family && !reach){
            switch((trial>>8)&3){
            case 0:x=900;break;
            case 1:y=900;break;
            case 2:width=0;break;
            case 3:height=0;break;
            }
        }
        MEM32(0x53e0b8)=0x600000;MEM32(0x60000c)=0x601000;
        MEM32(0x601008)=0;MEM32(0x60100c)=0;
        MEM32(0x601018)=640;MEM32(0x60101c)=480;
        MEM32(0x57969c)=(trial&1024)?1u:0u;
        MEM32(0x579604)=opacity;
        MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
        MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
        MEM32(0x579684)=0;MEM32(0x579688)=0;
        MEM32(0x57963c)=word;MEM32(0x579640)=token;
        MEM32(0x5429c8)=mode;g_fp_top=0;
        memset(hle_ptr(0x660000),0,128);
        if(family){eax=x;edx=y;ebx=width;ecx=height;}
        else{
            uint32_t a=(trial&1)?900u:10u,b=a+10u;
            MEM32(0x602000)=a|(a<<16);MEM32(0x602004)=b|(a<<16);
            MEM32(0x602008)=b|(b<<16);MEM32(0x60200c)=a|(b<<16);
            eax=0x602000;edx=0x602004;ebx=0x602008;ecx=0x60200c;
        }
        esi=0x11223344;edi=0x22334455;ebp=0x33445566;
        esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
        if(family){
            for(unsigned i=0;i<6;i++)MEM32(esp+4+i*4)=16+i*4;
            MEM32(esp+28)=0;MEM32(esp+32)=alpha;
        }else{
            MEM32(esp+4)=16;MEM32(esp+8)=32;MEM32(esp+12)=alpha;
        }
        functions[family]();
        assert(esp==0x700000+(family?36u:16u));
        assert(esi==0x11223344 && edi==0x22334455 && ebp==0x33445566);
        assert((MEM32(0x579684)!=0)==reach);
        gp_engine_material_state state;
        gp_engine_material_setup setup={mode,5,6,0};
        gp_engine_polygon_cache cache={word,token};
        gp_engine_polygon_events result;
        assert(gp_engine_material_begin(&state,&setup));
        assert(gp_engine_material_aux_variant(&state,&cache,entries[family],reach,
            opacity,alpha,&result));
        if(cache.current_state_word!=MEM32(0x57963c) ||
           cache.current_device_texture_token!=MEM32(0x579640) ||
           result.event_count!=MEM16(0x660002)){
            fprintf(stderr,"Mismatch family=%u trial=%u reach=%u count=%u/%u word=%08x/%08x token=%08x/%08x\n",
                family,trial,reach,result.event_count,MEM16(0x660002),
                cache.current_state_word,MEM32(0x57963c),
                cache.current_device_texture_token,MEM32(0x579640));abort();
        }
        for(unsigned i=0;i<result.event_count;i++){
            uint32_t at=0x660004+i*8;
            assert(result.events[i].id==MEM32(at) && result.events[i].value==MEM32(at+4));
        }
        total_events+=result.event_count;
        if(reach)drawn++;else empty++;
        compared++;
    }
    printf("Original 49EFC8/4A00CC auxiliary material: %u cases (%u drawn/%u empty), %u ordered events; both cache words match\n",
        compared,drawn,empty,total_events);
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
                raise ValueError(f'Changed or duplicated original auxiliary body {entry:08X}')
            found[entry]=body
    if set(found)!=set(ENTRIES):raise ValueError('Missing original auxiliary body')
    body=found[0x0049EFC8]
    if body.count('MEM64(esp)')!=8:raise ValueError('Changed packed original reads')
    found[0x0049EFC8]=body.replace('MEM64(esp)','original_packed_u64(esp)')
    with tempfile.TemporaryDirectory(prefix='gp-aux-material-oracle-') as d:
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
