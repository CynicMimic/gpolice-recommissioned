#!/usr/bin/env python3
"""Compare six hash-pinned original polygon state tails with the tracker."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile

import pefile
import native_polygon_original as polygon
import native_render_line_original as oracle

ROOT = Path(__file__).resolve().parents[1]

INJECT = r'''
            gp_engine_material_state material_state;
            gp_engine_material_setup material_setup={MEM32(0x5429c8),5,6,0};
            gp_engine_polygon_cache material_cache={initial_cache_word,initial_texture_token};
            gp_engine_polygon_events material_events;
            assert(gp_engine_material_begin(&material_state,&material_setup));
            assert(gp_engine_material_polygon_variant(&material_state,&material_cache,
                    entries[family],trial%2,&material_events));
            assert(material_cache.current_state_word==MEM32(0x57963c));
            assert(material_cache.current_device_texture_token==MEM32(0x579640));
            assert(material_events.event_count==MEM16(0x660002));
            material_events_total+=material_events.event_count;
            for(unsigned mi=0;mi<material_events.event_count;mi++){
                uint32_t at=0x660004+mi*8;
                if(material_events.events[mi].id!=MEM32(at) ||
                   material_events.events[mi].value!=MEM32(at+4)){
                    fprintf(stderr,"state mismatch family%u trial%u event%u native%u=%u original%u=%u\n",
                            family,trial,mi,material_events.events[mi].id,
                            material_events.events[mi].value,MEM32(at),MEM32(at+4));
                    abort();
                }
            }
'''

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--exe', type=Path, required=True)
    ap.add_argument('--sanitize', action='store_true')
    args = ap.parse_args()
    manifest = json.loads((ROOT/'src/render/oem-seams.json').read_text())
    if hashlib.sha256(args.exe.read_bytes()).hexdigest() != manifest['original_sha256']:
        raise ValueError('Changed original OEM executable')
    spec = importlib.util.spec_from_file_location('renderer', ROOT/'scripts/integrate_native_render.py')
    renderer = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(renderer)
    found = {}
    helper = None
    for path in (ROOT/'generated').glob('recomp_*.c'):
        for match in oracle.PATTERN.finditer(path.read_text()):
            entry = int(match[1], 16)
            if entry == 0x4a9f00:
                helper = match[0]
            if entry not in polygon.ENTRIES:
                continue
            body = match[0].replace(renderer.hook(entry), '')
            body = body.replace(f'    gp_native_session_require_frame(0x{entry:08X}u);\n', '')
            body = body.replace(f'    gp_native_engine_require_primitive(0x{entry:08X}u);\n', '')
            pin = manifest['primitive_entry_source_sha256'][f'0x{entry:08X}']
            if hashlib.sha256(body.encode()).hexdigest() != pin or entry in found:
                raise ValueError(f'Changed or duplicated original body {entry:08X}')
            found[entry] = body
    if set(found) != set(polygon.ENTRIES) or not helper:
        raise ValueError('Missing original polygon/helper')
    if hashlib.sha256(helper.encode()).hexdigest() != \
            '724e778018cbbd5ba4011f69f84aa60366f4df08094909bbc4482f469050158c':
        raise ValueError('Changed original truncation helper')
    main = polygon.MAIN.replace('MEM32(0x5429c8)=27;',
                                'MEM32(0x5429c8)=trial%7==0?33:27;')
    main = main.replace('static uint32_t state=0x496530;',
                        'static uint32_t state=0x496530;\n'
                        'static unsigned material_events_total=0;')
    main = main.replace('functions[family]();',
        'uint32_t initial_cache_word=MEM32(0x57963c);'
        'uint32_t initial_texture_token=MEM32(0x579640);'
        'functions[family]();')
    main = main.replace('        if(face->vertex_count){',
                        '        if(face->vertex_count){\n'+INJECT, 1)
    main = main.replace('PASS six original polygons: %u cases, %u emitted, %u vertices; positions/lighting/opacity/depth mapping/fan indices/ABI\\n",compared,emitted,total_vertices',
                        'PASS six original polygon material tails: %u cases, %u emitted, %u state events; original cache words and ordered state commands\\n",compared,emitted,material_events_total')
    prefix = polygon.PREFIX + '#include "engine_material_state.h"\n'
    with tempfile.TemporaryDirectory(prefix='gp-material-original-') as d:
        path = Path(d)
        source = path/'oracle.c'
        binary = path/'oracle'
        image = path/'image.bin'
        source.write_text(prefix+helper+'\n'.join(found[e] for e in polygon.ENTRIES)+main)
        image.write_bytes(pefile.PE(str(args.exe)).get_memory_mapped_image())
        sanitize = ['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if args.sanitize else []
        includes = ['-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),
                    '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
                    '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32')]
        native_objects = []
        for name in ('engine_polygon_variants','engine_material_state'):
            obj = path/(name+'.o')
            subprocess.run(['cc','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-std=c11','-O1','-UNDEBUG',*includes,
                            *sanitize,'-c',str(ROOT/'src/render'/f'{name}.c'),
                            '-o',str(obj)],check=True)
            native_objects.append(str(obj))
        # The lifted original reads packed x86 records. Disable alignment
        # checking on that translation unit only; native objects retain full
        # ASan/UBSan instrumentation.
        command = ['cc','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1',
                   '-DRECOMP_STRICT_DISPATCH=1',*includes,str(source),
                   *native_objects,'-lm','-o',str(binary),*sanitize]
        if args.sanitize:
            command += ['-fno-sanitize=alignment']
        subprocess.run(command,check=True)
        run = subprocess.run([str(binary),str(image)],capture_output=True,text=True,
            env=__import__('os').environ | {
                'ASAN_OPTIONS':'detect_leaks=0:halt_on_error=1:abort_on_error=1',
                'UBSAN_OPTIONS':'halt_on_error=1:print_stacktrace=1'})
        print(run.stdout,end='')
        print(run.stderr,end='')
        run.check_returncode()

if __name__ == '__main__':
    main()
