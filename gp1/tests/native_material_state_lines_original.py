#!/usr/bin/env python3
"""Compare six hash-pinned original line state packets/cache words."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import tempfile

import pefile
import native_render_line_original as line

ROOT = Path(__file__).resolve().parents[1]

INJECT = r'''
        gp_engine_material_state material_state;
        gp_engine_material_setup material_setup={MEM32(0x5429c8),5,6,0};
        gp_engine_polygon_cache material_cache={initial_cache_word,initial_texture_token};
        gp_engine_polygon_events material_events;
        assert(gp_engine_material_begin(&material_state,&material_setup));
        assert(gp_engine_material_line_variant(&material_state,&material_cache,
                    entries[family],MEM32(0x579604),
                    input.arguments[input.argument_count-1],&material_events));
        assert(material_cache.current_state_word==MEM32(0x57963c));
        assert(material_cache.current_device_texture_token==MEM32(0x579640));
        assert(material_events.event_count==MEM16(0x660002));
        material_events_total+=material_events.event_count;
        for(unsigned mi=0;mi<material_events.event_count;mi++){
            uint32_t at=0x660004+mi*8;
            if(material_events.events[mi].id!=MEM32(at) ||
               material_events.events[mi].value!=MEM32(at+4)){
                fprintf(stderr,"line state mismatch family%u trial%u event%u native%u=%u original%u=%u\n",
                        family,test,mi,material_events.events[mi].id,
                        material_events.events[mi].value,MEM32(at),MEM32(at+4));
                abort();
            }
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
    renderer=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(renderer)
    found={}
    for path in (ROOT/'generated').glob('recomp_*.c'):
        for match in line.PATTERN.finditer(path.read_text()):
            entry=int(match[1],16)
            if entry not in line.ENTRIES:continue
            body=match[0].replace(renderer.hook(entry),'')
            body=body.replace(f'    gp_native_engine_require_primitive(0x{entry:08X}u);\n','')
            pin=manifest['primitive_entry_source_sha256'][f'0x{entry:08X}']
            if hashlib.sha256(body.encode()).hexdigest()!=pin or entry in found:
                raise ValueError(f'Changed or duplicated original line body {entry:08X}')
            found[entry]=body
    if set(found)!=set(line.ENTRIES):raise ValueError('Missing original line body')
    main=line.MAIN.replace('static unsigned random_state=0x741192;',
        'static unsigned random_state=0x741192;\nstatic unsigned material_events_total=0;')
    main=main.replace('MEM32(0x579640)=0;MEM8(0x57963c)=0;g_fp_top=0;',
        'MEM32(0x579640)=test%3?0:99;'
        'MEM8(0x57963c)=(test%4?2:0)|((test%2&&test%3)?8:0);'
        'MEM32(0x5429c8)=test%7==0?33:27;g_fp_top=0;')
    main=main.replace('functions[family]();',
        'uint32_t initial_cache_word=MEM32(0x57963c);'
        'uint32_t initial_texture_token=MEM32(0x579640);'
        'functions[family]();')
    main=main.replace('        assert(g_esp==',INJECT+'        assert(g_esp==',1)
    main=main.replace('Original line preparation: %u cases across six callbacks passed\\n",compared',
        'Original line material state: %u cases, %u ordered events; cache and packet match\\n",compared,material_events_total')
    prefix=line.PREFIX+'#include "engine_material_state.h"\n'
    with tempfile.TemporaryDirectory(prefix='gp-line-material-oracle-') as d:
        path=Path(d);source=path/'oracle.c';binary=path/'oracle';image=path/'image.bin'
        source.write_text(prefix+'\n'.join(found[e] for e in line.ENTRIES)+main)
        image.write_bytes(pefile.PE(str(args.exe)).get_memory_mapped_image())
        sanitize=['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if args.sanitize else []
        includes=['-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),
                  '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
                  '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32')]
        native=[]
        for name in ('engine_line_variants','engine_lines','engine_material_state'):
            obj=path/(name+'.o')
            subprocess.run(['cc','-std=c11','-O1','-UNDEBUG',*includes,*sanitize,
                            '-c',str(ROOT/'src/render'/f'{name}.c'),'-o',str(obj)],check=True)
            native.append(str(obj))
        command=['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1',
                 '-DRECOMP_STRICT_DISPATCH=1',*includes,str(source),*native,
                 '-lm','-o',str(binary),*sanitize]
        if args.sanitize:command+=['-fno-sanitize=alignment']
        subprocess.run(command,check=True)
        result=subprocess.run([str(binary),str(image)],capture_output=True,text=True,
            env=os.environ | {'ASAN_OPTIONS':'detect_leaks=0:halt_on_error=1:abort_on_error=1',
                              'UBSAN_OPTIONS':'halt_on_error=1:print_stacktrace=1'})
        print(result.stdout,end='');print(result.stderr,end='');result.check_returncode()

if __name__=='__main__':main()
