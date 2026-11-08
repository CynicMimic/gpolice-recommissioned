#!/usr/bin/env python3
"""Hash-pinned original 49FD04 rectangle state and clipped-no-draw differential."""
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
ENTRY=0x0049FD04
PREFIX=oracle.PREFIX.replace('#include "engine_line_variants.h"',
                            '#include "engine_material_state.h"')
MAIN=r'''
int main(int argc,char **argv){
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);assert(!ferror(f));fclose(f);
    unsigned compared=0,drawn=0,empty=0,events=0;
    for(unsigned trial=0;trial<2048;trial++){
        unsigned reach=(trial>>6)&1;
        uint32_t initial_word=0xA5B60000u | ((trial&1)?2u:0u) |
            ((trial&2)?8u:0u) | ((trial&256)?4u:0u);
        uint32_t initial_token=(trial&4)?0x12345678u:0u;
        uint32_t opacity=(trial&8)?0x80000000u:0u;
        uint32_t alpha=(trial&16)?255u:128u;
        uint32_t mode=(trial&32)?33u:27u;
        uint32_t x=10,y=10,width=20,height=20;
        if(!reach){
            switch((trial>>9)&3){
            case 0:x=900;break;
            case 1:y=900;break;
            case 2:width=0;break;
            case 3:height=0;break;
            }
        }
        MEM32(0x53e0b8)=0x600000;MEM32(0x60000c)=0x601000;
        MEM32(0x601008)=0;MEM32(0x60100c)=0;
        MEM32(0x601018)=640;MEM32(0x60101c)=480;
        MEM32(0x57969c)=(trial&128)?1u:0u;
        MEM32(0x579604)=opacity;
        MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
        MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
        MEM32(0x579684)=0;MEM32(0x579688)=0;
        memset(hle_ptr(0x660000),0,128);
        MEM32(0x57963c)=initial_word;MEM32(0x579640)=initial_token;
        MEM32(0x5429c8)=mode;g_fp_top=0;
        eax=x;edx=y;ebx=width;ecx=height;
        esi=0x11223344;edi=0x22334455;ebp=0x33445566;
        esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
        MEM32(esp+4)=32;MEM32(esp+8)=16;MEM32(esp+12)=8;MEM32(esp+16)=alpha;
        sub_0049FD04();
        assert(esp==0x700014 && esi==0x11223344 && edi==0x22334455 && ebp==0x33445566);
        assert((MEM32(0x579684)!=0)==reach);
        gp_engine_material_state state;
        gp_engine_material_setup setup={mode,5,6,0};
        gp_engine_polygon_cache cache={initial_word,initial_token};
        gp_engine_polygon_events result;
        assert(gp_engine_material_begin(&state,&setup));
        assert(gp_engine_material_rectangle_49fd04(&state,&cache,reach,opacity,alpha,&result));
        if(cache.current_state_word!=MEM32(0x57963c) ||
           cache.current_device_texture_token!=MEM32(0x579640) ||
           result.event_count!=MEM16(0x660002)){
            fprintf(stderr,"Mismatch trial=%u reach=%u packet=%u/%u cache=%08x/%08x token=%08x/%08x\n",
                trial,reach,result.event_count,MEM16(0x660002),cache.current_state_word,MEM32(0x57963c),
                cache.current_device_texture_token,MEM32(0x579640));abort();
        }
        for(unsigned i=0;i<result.event_count;i++){
            uint32_t at=0x660004+i*8;
            assert(result.events[i].id==MEM32(at) && result.events[i].value==MEM32(at+4));
        }
        events+=result.event_count;
        if(reach)drawn++;else empty++;
        compared++;
    }
    printf("Original 49FD04 rectangle material: %u cases (%u drawn/%u clipped), %u ordered events; both cache words match\n",
        compared,drawn,empty,events);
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
            body=body.replace('    gp_native_session_require_frame(0x0049FD04u);\n','')
            body=body.replace('    gp_native_engine_require_primitive(0x0049FD04u);\n','')
            pin=manifest['primitive_entry_source_sha256']['0x0049FD04']
            if hashlib.sha256(body.encode()).hexdigest()!=pin:
                raise ValueError('Changed or duplicated original rectangle body')
            found.append(body)
    if len(found)!=1:raise ValueError('Missing or duplicated original rectangle body')
    with tempfile.TemporaryDirectory(prefix='gp-rectangle-material-oracle-') as d:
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
