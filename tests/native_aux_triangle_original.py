#!/usr/bin/env python3
"""Hash-pinned original 49FA10 geometry/material differential oracle."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import pefile
import native_render_line_original as oracle

ROOT = Path(__file__).resolve().parents[1]
ENTRY = 0x0049FA10
PREFIX = oracle.PREFIX.replace('#include "engine_line_variants.h"',
                               '#include "engine_aux_triangle.h"\n#include "engine_material_state.h"')
MAIN = r'''
static uint32_t seed=0x49fa10;
static uint32_t next(void){seed=seed*1664525u+1013904223u;return seed;}
static float real(uint32_t at){float value;memcpy(&value,hle_ptr(at),4);return value;}
int main(int argc,char **argv){
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);
    g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *f=fopen(argv[1],"rb");assert(f);
    assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);assert(!ferror(f));fclose(f);
    unsigned events=0;
    for(unsigned trial=0;trial<4096;trial++){
        gp_engine_aux_triangle_input input={0};gp_engine_aux_triangle native;
        input.x0=next();input.y0=next();input.x1=next();input.y1=next();
        for(unsigned i=0;i<12;i++)input.stack_words[i]=next();
        input.stack_words[11]=trial%4==0?0:trial%4==1?128:trial%4==2?255:next();
        assert(gp_engine_decode_aux_triangle_49fa10(&input,&native));
        uint32_t initial=0xA5B60000u|((trial&1)?2u:0u)|((trial&2)?8u:0u);
        uint32_t opacity=(trial&4)?0x80000000u:0u;
        uint32_t mode=(trial&8)?33u:27u;
        MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
        MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
        MEM32(0x579684)=0;MEM32(0x579688)=0;
        MEM32(0x57963c)=initial;MEM32(0x579640)=0x12345678u;
        MEM32(0x579604)=opacity;MEM32(0x5429c8)=mode;
        memset(hle_ptr(0x660000),0,64);
        eax=input.x0;edx=input.y0;ebx=input.x1;ecx=input.y1;
        esi=0x11223344;edi=0x22334455;ebp=0x33445566;
        esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
        for(unsigned i=0;i<12;i++)MEM32(esp+4+4*i)=input.stack_words[i];
        g_fp_top=0;sub_0049FA10();
        assert(esp==0x700034&&esi==0x11223344&&edi==0x22334455&&ebp==0x33445566);
        assert(MEM32(0x579684)==3&&MEM32(0x579688)==1);
        assert(MEM32(0x579640)==0x12345678u);
        for(unsigned i=0;i<3;i++){
            uint32_t at=0x650000+32*i;gp_render_vertex *v=&native.vertices[i];
            if(real(at)!=v->x||real(at+4)!=v->y||real(at+8)!=v->depth||
               real(at+12)!=v->reciprocal_w||real(at+24)!=v->u||real(at+28)!=v->v){
                fprintf(stderr,"trial%u vertex%u orig %g %g %g %g %g %g native %g %g %g %g %g %g\n",
                    trial,i,real(at),real(at+4),real(at+8),real(at+12),real(at+24),real(at+28),
                    v->x,v->y,v->depth,v->reciprocal_w,v->u,v->v);abort();
            }
            uint32_t colour=(uint32_t)v->rgba[3]<<24|(uint32_t)v->rgba[0]<<16|
                            (uint32_t)v->rgba[1]<<8|v->rgba[2];
            assert(MEM32(at+16)==colour);
        }
        gp_engine_material_state state;gp_engine_material_setup setup={mode,5,6,0};
        gp_engine_polygon_cache cache={initial,0x12345678u};gp_engine_polygon_events decoded;
        assert(gp_engine_material_begin(&state,&setup));
        assert(gp_engine_material_aux_triangle_49fa10(&state,&cache,opacity,
                native.opacity_argument,&decoded));
        assert(cache.current_state_word==MEM32(0x57963c)&&
               cache.current_device_texture_token==MEM32(0x579640));
        assert(decoded.event_count==MEM16(0x660002));
        for(unsigned i=0;i<decoded.event_count;i++){
            assert(decoded.events[i].id==MEM32(0x660004+8*i));
            assert(decoded.events[i].value==MEM32(0x660008+8*i));
        }
        uint32_t at=0x660004+8*decoded.event_count;
        assert(MEM8(at)==3&&MEM16(at+2)==1&&MEM16(at+4)==0&&
               MEM16(at+6)==1&&MEM16(at+8)==2);
        events+=decoded.event_count;
    }
    printf("Original 49FA10: 4096 geometry/material/ABI cases, %u ordered state events passed\n",events);
    free(arena);return 0;
}
'''

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe',type=Path,required=True)
    parser.add_argument('--sanitize',action='store_true')
    args=parser.parse_args()
    manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
    if hashlib.sha256(args.exe.read_bytes()).hexdigest()!=manifest['original_sha256']:
        raise ValueError('Changed original OEM executable')
    source=(ROOT/'generated/recomp_0100.c').read_text()
    match=re.search(r'void sub_0049FA10\(void\) \{.*?\n\}',source,re.S)
    if not match:raise ValueError('Missing original 49FA10 body')
    body=match.group(0).replace('    gp_native_session_require_frame(0x0049FA10u);\n','').replace(
        '    gp_native_engine_require_primitive(0x0049FA10u);\n','')
    if hashlib.sha256(body.encode()).hexdigest()!=manifest['primitive_entry_source_sha256']['0x0049FA10']:
        raise ValueError('Changed original 49FA10 body')
    with tempfile.TemporaryDirectory(prefix='gp-aux-triangle-oracle-') as tmp:
        directory=Path(tmp);c=directory/'oracle.c';binary=directory/'oracle';image=directory/'image.bin'
        c.write_text(PREFIX+body+MAIN)
        image.write_bytes(pefile.PE(str(args.exe)).get_memory_mapped_image())
        flags=['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if args.sanitize else []
        cmd=['cc','-std=gnu11','-O1','-UNDEBUG','-ffunction-sections','-fdata-sections',
             '-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
             '-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),
             '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
             '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),
             str(c),str(ROOT/'src/render/engine_aux_triangle.c'),
             str(ROOT/'src/render/engine_material_state.c'),'-Wl,--gc-sections',
             '-lm','-o',str(binary),*flags]
        if args.sanitize:cmd+=['-fno-sanitize=alignment']
        subprocess.run(cmd,check=True)
        run=subprocess.run([str(binary),str(image)],capture_output=True,text=True,
            env=os.environ|{'ASAN_OPTIONS':'detect_leaks=0:halt_on_error=1:abort_on_error=1',
                            'UBSAN_OPTIONS':'halt_on_error=1:print_stacktrace=1'})
        print(run.stdout,end='');print(run.stderr,end='');run.check_returncode()

if __name__=='__main__':main()
