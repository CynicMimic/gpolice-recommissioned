#!/usr/bin/env python3
"""Compare pinned original 4A6900/494ED4 material packets and no-draw exits."""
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
import native_render_line_original as oracle

ROOT=Path(__file__).resolve().parents[1]
ENTRY=0x004A6900
BACKGROUND_CALLEE_SHA='133456efa9cbd57b8c8fcded2bf5cacce9ea06155fc5d98d8e5a081a64b37ca9'
PREFIX=oracle.PREFIX.replace('#include "engine_line_variants.h"',
                            '#include "engine_material_state.h"').replace(
    'void sub_004A0D08(void){abort();}void sub_004A08B8(void){abort();}',
    'void sub_004A0D08(void){esp+=4;}void sub_004A08B8(void){esp+=4;}')+r'''
void sub_00482396(void){abort();}
void sub_0047F8B8(void){abort();}
void sub_0047F888(void){abort();}
'''
MAIN=r'''
int main(int argc,char **argv){
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);assert(!ferror(f));fclose(f);
    unsigned compared=0,drawn=0,empty=0,events=0;
    for(unsigned trial=0;trial<640;trial++){
        unsigned branch=trial%5,draw=branch==0;
        uint32_t mode=(trial&1)?33u:27u;
        uint32_t word=0xA5B60000u|((trial&2)?2u:0u)|((trial&4)?8u:0u)|((trial&8)?4u:0u);
        uint32_t token=(trial&16)?0xABCDEFu:0u;
        uint32_t tokens[6];
        for(unsigned i=0;i<6;i++){
            tokens[i]=0x10000u+trial*16+i;
            MEM32(0x579500+i*4)=tokens[i];
        }
        MEM32(0x57969c)=branch==2?0u:1u;
        MEM8(0x57962c)=branch==3?0u:2u;
        MEM8(0x5689f8)=POST_CREATE_CONTINUATION&&draw?0u:0x80u;
        MEM32(0x5689e8)=0;
        MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
        MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
        MEM32(0x579684)=0;MEM32(0x579688)=0;
        MEM32(0x5694d8)=0xCAFEBABEu;
        MEM32(0x57963c)=word;MEM32(0x579640)=token;
        MEM32(0x5429c8)=mode;
        memset(hle_ptr(0x660000),0,512);
        eax=branch==1?0xffffffffu:0u;edx=13;ebx=19;ecx=27;
        esi=0x1234;edi=0x5678;ebp=0x9abc;esp=0x700000;
        MEM32(esp)=RECOMP_RETADDR;MEM32(esp+4)=31;
        MEM32(esp+8)=3;MEM32(esp+12)=7;MEM32(esp+16)=branch==4?0u:1u;
        g_fp_top=0;sub_004A6900();
        assert(esp==0x700014 && esi==0x1234 && edi==0x5678 && ebp==0x9abc);
        assert(MEM32(0x579684)==(draw?27u:0u));
        gp_engine_material_state state;
        gp_engine_material_setup setup={mode,5,6,0};
        gp_engine_polygon_cache cache={word,token};
        gp_engine_image_events out;
        assert(gp_engine_material_begin(&state,&setup));
        assert(gp_engine_material_image_4a6900(&state,&cache,
            draw?(POST_CREATE_CONTINUATION?GP_IMAGE_MATERIAL_POST_CREATE:
                  GP_IMAGE_MATERIAL_CACHED):GP_IMAGE_MATERIAL_NO_DRAW,
            POST_CREATE_CONTINUATION&&draw,
            MEM32(0x5694d8),tokens,&out));
        assert(cache.current_state_word==MEM32(0x57963c));
        assert(cache.current_device_texture_token==MEM32(0x579640));
        assert(out.event_count==(draw?19u:0u));
        if(draw){
            assert(MEM8(0x660000)==8 && MEM8(0x660001)==8 && MEM16(0x660002)==1);
            assert(MEM32(0x660004)==out.events[0].id);
            assert(MEM32(0x660008)==out.events[0].value);
        }
        for(unsigned tile=0;tile<draw*6;tile++){
            uint32_t at=0x660018+tile*48u;
            assert(MEM8(at)==8 && MEM8(at+1)==8 && MEM16(at+2)==3);
            for(unsigned e=0;e<3;e++){
                assert(out.events[1+tile*3+e].id==MEM32(at+4+e*8));
                assert(out.events[1+tile*3+e].value==MEM32(at+8+e*8));
            }
        }
        if(!draw)assert(MEM16(0x660002)==0);
        events+=out.event_count;
        if(draw)drawn++;else empty++;
        compared++;
    }
    printf("Original 4A6900 image material: %u cases (%u %s/%u early no-draw), %u ordered events; both cache words match\n",
        compared,drawn,POST_CREATE_CONTINUATION?"post-create continuations":"cached draws",empty,events);
    free(arena);return 0;
}
'''

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--sanitize',action='store_true')
    ap.add_argument('--post-create-continuation',action='store_true',
                    help='exercise the original material continuation after a controlled successful creation boundary')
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
            body=body.replace('    gp_native_session_require_frame(0x004A6900u);\n','')
            body=body.replace('    gp_native_engine_require_primitive(0x004A6900u);\n','')
            pin=manifest['primitive_entry_source_sha256']['0x004A6900']
            if hashlib.sha256(body.encode()).hexdigest()!=pin:
                raise ValueError('Changed original image body')
            found.append(body)
    if len(found)!=1:raise ValueError('Missing or duplicated original image body')
    if args.post_create_continuation:
        boundary='L_004A6CF6:\n'
        if found[0].count(boundary)!=1 or found[0].count('goto L_004A6981; /* 0x004A7038')!=1:
            raise ValueError('Changed original creation control flow')
        found[0]=found[0].replace(boundary,
            boundary+'    MEM8(0x5689f8) |= 0x80u; goto L_004A6981; /* controlled post-create continuation */\n',1)
    callee_text=(ROOT/'generated/recomp_0092.c').read_text()
    callee_match=re.search(r'^void sub_00494ED4\(void\) \{.*?^\}',callee_text,re.M|re.S)
    if not callee_match or hashlib.sha256(callee_match[0].encode()).hexdigest()!=BACKGROUND_CALLEE_SHA:
        raise ValueError('Changed original background callee')
    with tempfile.TemporaryDirectory(prefix='gp-image-material-oracle-') as d:
        p=Path(d);source=p/'oracle.c';binary=p/'oracle';image=p/'image.bin'
        source.write_text(PREFIX+callee_match[0]+found[0]+MAIN)
        image.write_bytes(pefile.PE(str(args.exe)).get_memory_mapped_image())
        san=['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if args.sanitize else []
        includes=['-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),
                  '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
                  '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32')]
        obj=p/'engine_material_state.o'
        subprocess.run(['cc','-std=c11','-O1','-UNDEBUG',*includes,*san,'-c',
            str(ROOT/'src/render/engine_material_state.c'),'-o',str(obj)],check=True)
        cmd=['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1',
            '-DRECOMP_STRICT_DISPATCH=1',
            '-DPOST_CREATE_CONTINUATION='+('1' if args.post_create_continuation else '0'),
            *includes,str(source),str(obj),'-lm',
            '-o',str(binary),*san]
        if args.sanitize:cmd+=['-fno-sanitize=alignment']
        subprocess.run(cmd,check=True)
        run=subprocess.run([str(binary),str(image)],capture_output=True,text=True,
            env=os.environ|{'ASAN_OPTIONS':'detect_leaks=0:halt_on_error=1:abort_on_error=1',
                            'UBSAN_OPTIONS':'halt_on_error=1:print_stacktrace=1'})
        if args.post_create_continuation:
            print('Controlled original post-create material continuation; COM creation bypassed after source hash check')
        print(run.stdout,end='');print(run.stderr,end='');run.check_returncode()

if __name__=='__main__':main()
