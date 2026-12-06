#!/usr/bin/env python3
"""Original-code differential of three UI callbacks through the material tracker."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_ui_material_original as ui

ROOT=Path(__file__).resolve().parents[1]
ENTRIES=ui.ENTRIES
PREFIX=ui.PREFIX.replace('#include "engine_ui_material.h"',
                         '#include "engine_material_state.h"')
MAIN=ui.MAIN
needle='  assert(gp_engine_ui_material_events(&in,&native,error,sizeof error));'
insertion=needle+r'''
  gp_engine_material_state tracked,from_original;
  gp_engine_material_setup setup={in.alpha_state_id,5,6,0};
  gp_engine_polygon_cache tracked_cache={cache,prior};
  assert(gp_engine_material_begin(&tracked,&setup));
  assert(gp_engine_material_apply_ui_result(&tracked,&tracked_cache,&in,&native));
  assert(tracked.transition_count==native.event_count);
'''
if MAIN.count(needle)!=1:raise ValueError('Changed UI oracle decode site')
MAIN=MAIN.replace(needle,insertion)
needle='  if(MEM32(0x579640)!=native.bound_texture){'
insertion=r'''
  assert(tracked_cache.current_state_word==MEM32(0x57963c));
  assert(tracked_cache.current_device_texture_token==MEM32(0x579640));
  assert(gp_engine_material_begin(&from_original,&setup));
  if(!empty_quad){
   unsigned original_count=MEM16(0x660002);
   assert(original_count==tracked.transition_count);
   for(unsigned event=0;event<original_count;event++){
    uint32_t at=0x660004+event*8;
    assert(gp_engine_material_apply(&from_original,MEM32(at),MEM32(at+4)));
   }
  }
  assert(!memcmp(&tracked,&from_original,sizeof tracked));
''' + needle
if MAIN.count(needle)!=1:raise ValueError('Changed UI oracle comparison site')
MAIN=MAIN.replace(needle,insertion)

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--sanitize',action='store_true')
    args=ap.parse_args()
    manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
    found={}
    pat=re.compile(r'^void sub_([0-9A-F]+)\(void\) \{.*?^\}',re.M|re.S)
    for path in (ROOT/'generated').glob('recomp_*.c'):
        for match in pat.finditer(path.read_text()):
            entry=int(match[1],16)
            if entry not in ENTRIES:continue
            if entry in found:raise ValueError(f'Duplicate original {entry:08X}')
            body=match[0]
            body=body.replace(f'    gp_native_session_require_frame(0x{entry:08X}u);\n','')
            body=body.replace(f'    gp_native_engine_require_primitive(0x{entry:08X}u);\n','')
            body=re.sub(r'    if \(gp_native_[^\n]+\) \{ esp \+= \d+; RECOMP_RETURN\(\); \}\n','',body,count=1)
            pin=manifest['primitive_entry_source_sha256'][f'0x{entry:08X}']
            if hashlib.sha256(body.encode()).hexdigest()!=pin:
                raise ValueError(f'Changed original UI body {entry:08X}')
            found[entry]=body
    if set(found)!=set(ENTRIES):raise ValueError('Missing original UI body')
    with tempfile.TemporaryDirectory(prefix='gp-ui-tracker-oracle-') as d:
        p=Path(d);source=p/'oracle.c';binary=p/'oracle'
        source.write_text(PREFIX+'\n'.join(found[e] for e in ENTRIES)+MAIN)
        san=['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if args.sanitize else []
        includes=['-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),
                  '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
                  '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32')]
        native_objects=[]
        for name in ('engine_ui_material','engine_material_state'):
            obj=p/(name+'.o')
            subprocess.run(['cc','-std=c11','-O1','-UNDEBUG','-Wall','-Wextra',
                '-Werror',*includes,*san,'-c',str(ROOT/'src/render'/(name+'.c')),
                '-o',str(obj)],check=True)
            native_objects.append(str(obj))
        cmd=['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1',
            '-DRECOMP_STRICT_DISPATCH=1',*includes,str(source),*native_objects,
            '-lm','-o',str(binary),*san]
        if args.sanitize:cmd+=['-fno-sanitize=alignment']
        subprocess.run(cmd,check=True)
        run=subprocess.run([str(binary)],capture_output=True,text=True,
            env=os.environ|{'ASAN_OPTIONS':'detect_leaks=0:halt_on_error=1:abort_on_error=1',
                            'UBSAN_OPTIONS':'halt_on_error=1:print_stacktrace=1'})
        print(run.stdout,end='');print(run.stderr,end='');run.check_returncode()

if __name__=='__main__':main()
