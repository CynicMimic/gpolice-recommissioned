#!/usr/bin/env python3
"""Differential OEM state-command and cache-word oracle for textured callbacks."""
from lifted_fixture_abi import update_archived_body
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import native_textured_variants_original as geometry

ROOT=Path(__file__).resolve().parents[1]
ENTRIES=geometry.ENTRIES
PREFIX=geometry.PREFIX.replace('#include "engine_textured_variants.h"',
    '#include "engine_textured_material.h"')
MAIN=r'''
static unsigned seed=0x49bc80;
static unsigned rng(void){seed=seed*1664525u+1013904223u;return seed;}
static const uint32_t entries[]={0x499138,0x499608,0x49b5e4,0x49b5f4};
static void (*const bodies[])(void)={sub_00499138,sub_00499608,sub_0049B5E4,sub_0049B5F4};
static void write_float(uint32_t at,float value){memcpy(hle_ptr(at),&value,4);}
int main(void){
    void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    unsigned cases=0,events=0;
    for(unsigned family=0;family<4;family++)for(unsigned trial=0;trial<8192;trial++){
        unsigned count=3+rng()%6,slot=3,texture_index=2;
        MEM32(0x53e000)=0x600000;MEM16(0x600000)=count;
        MEM32(0x53e020)=0x620000;MEM16(0x600504)=texture_index;
        uint32_t record=0x5429e0+texture_index*72;
        MEM32(record)=0x640000;MEM32(record+0x44)=slot;
        uint32_t binding=0x123+((trial/4)%3);
        MEM32(0x5694d0+slot*24+8)=binding;
        write_float(record+0x2c,1.f/65535.f);write_float(record+0x30,1.f/65535.f);
        write_float(record+0x3c,0);write_float(record+0x40,0);
        uint8_t flags5=(uint8_t)((trial%8)*16);
        if(trial%19==0)flags5|=0x30;
        MEM8(record+5)=flags5;
        uint8_t face_flags6=(trial/7)%2;
        MEM8(0x600506)=face_flags6;
        MEM32(0x53e01c)=rng()%256;MEM32(0x53e00c)=rng()%256;MEM32(0x53e004)=rng()%256;
        MEM32(0x525724)=0x600700;MEM32(0x600708)=460;
        MEM32(0x53e018)=0x600800;MEM16(0x60084a)=4096;
        MEM32(0x5429d0)=320;MEM32(0x5429d4)=240;MEM32(0x53e010)=0;
        MEM32(0x588afc)=640;MEM32(0x588b00)=480;
        MEM32(0x579604)=(trial/3)%2;MEM32(0x579608)=trial%5?rng()%255:255;
        MEM32(0x5796a0)=(trial/5)%2;
        MEM32(0x5429c8)=trial%11?27:33;
        MEM32(0x5429b8)=2;MEM32(0x5429bc)=2;
        MEM32(0x5429c0)=5;MEM32(0x5429c4)=6;
        MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
        MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
        MEM32(0x579684)=0;MEM32(0x579688)=0;
        uint32_t cache=(rng()&0x3e)|((rng()%4)<<10)|((rng()&0x55)<<16);
        uint32_t desired=(rng()&0x3e)|((rng()%4)<<10)|((rng()&0x55)<<16);
        MEM32(0x57963c)=cache;MEM32(0x579644)=desired;
        uint32_t previous_binding=(trial%4)?binding:binding+9;
        MEM32(0x579640)=previous_binding;
        for(unsigned i=0;i<count;i++){
            MEM16(0x600002+count*2+i*2)=i;
            MEM16(0x600008+count*4+i*4)=rng()%65536;
            MEM16(0x60000a+count*4+i*4)=rng()%65536;
            MEM32(0x620000+i*32)=10+i*20|((uint32_t)(uint16_t)(int16_t)-10<<16);
            MEM32(0x620000+i*32+0x1a)=(100+i*100)<<16;
        }
        gp_engine_textured_material_input in={0};
        in.entry=entries[family];in.polygon_count=count;in.cache_word=cache;
        in.desired_word=desired;in.bound_texture=previous_binding;in.texture_binding=binding;
        in.texture_flags5=flags5;in.face_flags6=face_flags6;
        in.opacity_enabled=MEM32(0x579604);in.opacity=MEM32(0x579608);
        in.alpha_capability=MEM32(0x5796a0);in.alpha_state_id=MEM32(0x5429c8);
        in.blend_primary_src=MEM32(0x5429b8);in.blend_primary_dst=MEM32(0x5429bc);
        in.blend_secondary_src=MEM32(0x5429c0);in.blend_secondary_dst=MEM32(0x5429c4);
        gp_engine_textured_material_result native;char error[256];
        assert(gp_engine_textured_material_events(&in,&native,error,sizeof error));
        eax=0x600500;ebx=0x11223344;ecx=0x22334455;edx=0x33445566;
        esi=0x44556677;edi=0x55667788;ebp=0x66778899;esp=0x700000;
        MEM32(esp)=RECOMP_RETADDR;g_fp_top=0;g_fpu_cw=0x037f;
        bodies[family]();
        assert(esp==0x700004&&g_fp_top==0);
        assert(MEM32(0x579640)==native.bound_texture);
        if(MEM32(0x57963c)!=native.cache_word){
            fprintf(stderr,"cache mismatch %08x trial%u flags%02x face%02x before%08x desired%08x original%08x native%08x\n",
                in.entry,trial,flags5,face_flags6,cache,desired,MEM32(0x57963c),native.cache_word);abort();
        }
        uint32_t packet=0x660000;
        assert(MEM8(packet)==8&&MEM8(packet+1)==8);
        unsigned n=MEM16(packet+2);if(n!=native.event_count){
            fprintf(stderr,"event count mismatch %08x trial%u flags%02x original%u native%zu\n",
                in.entry,trial,flags5,n,native.event_count);abort();
        }
        for(unsigned i=0;i<n;i++){
            uint32_t id=MEM32(packet+4+i*8),value=MEM32(packet+8+i*8);
            if(id!=native.events[i].id||value!=native.events[i].value){
                fprintf(stderr,"event mismatch %08x trial%u event%u original(%u,%u) native(%u,%u)\n",
                    in.entry,trial,i,id,value,native.events[i].id,native.events[i].value);abort();
            }
        }
        packet+=4+n*8;
        assert(MEM8(packet)==3&&MEM8(packet+1)==8&&MEM16(packet+2)==count-2);
        assert((MEM32(0x650000+0x10)>>24)==native.vertex_alpha);
        events+=n;cases++;
    }
    printf("PASS OEM textured material: %u cases, %u ordered render-state events, cache/binding/alpha/fan parity\n",cases,events);
    free(arena);return 0;
}
'''
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sanitize',action='store_true')
    parser.add_argument('--report',type=Path)
    args=parser.parse_args()
    manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
    local=ROOT/'local/stage3/next-textured-variants'
    generated={}
    pattern=re.compile(r'^void sub_([0-9A-F]+)\(void\) \{.*?^\}',re.M|re.S)
    for path in (ROOT/'generated').glob('recomp_*.c'):
        for match in pattern.finditer(path.read_text()):
            entry=int(match[1],16)
            if entry in (0x49bc80,)+ENTRIES:
                if entry in generated:raise ValueError(f'Duplicate original {entry:08x}')
                generated[entry]=match[0]
    bodies=[]
    for entry in (0x49bc80,)+ENTRIES:
        body=(local/f'{entry:08x}.c').read_text()
        body=body.replace(f'    gp_native_session_require_frame(0x{entry:08X}u);\n','')
        body=body.replace(f'    gp_native_engine_require_primitive(0x{entry:08X}u);\n','')
        body=update_archived_body(body,entry)
        expected=manifest['primitive_entry_source_sha256'].get(f'0x{entry:08X}')
        if expected and hashlib.sha256(body.encode()).hexdigest()!=expected:
            raise ValueError(f'Original body changed: {entry:08x}')
        current=generated.get(entry,'')
        current=current.replace(f'    if (gp_native_textured_variant_entry(0x{entry:08X}u, eax)) {{ esp += 4; RECOMP_RETURN(); }}\n','')
        current=current.replace(f'    gp_native_session_require_frame(0x{entry:08X}u);\n','')
        current=current.replace(f'    gp_native_engine_require_primitive(0x{entry:08X}u);\n','')
        if body!=current:raise ValueError(f'Extract differs from generated: {entry:08x}')
        bodies.append(body)
    with tempfile.TemporaryDirectory(prefix='gp-textured-material-') as d:
        d=Path(d);source=d/'oracle.c';native=d/'native.o';binary=d/'oracle'
        source.write_text(PREFIX+'\n'.join(bodies)+MAIN)
        flags=['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if args.sanitize else []
        subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-O1','-UNDEBUG',
            '-I'+str(ROOT/'src/render'),'-c',str(ROOT/'src/render/engine_textured_material.c'),
            '-o',str(native)]+flags,check=True)
        subprocess.run(['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1',
            '-DRECOMP_STRICT_DISPATCH=1','-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(source),str(native),
            '-lm','-o',str(binary)]+flags+(['-fno-sanitize=alignment'] if args.sanitize else []),check=True)
        env=os.environ.copy()
        if args.sanitize:
            env['ASAN_OPTIONS']='detect_leaks=0:halt_on_error=1'
            env['UBSAN_OPTIONS']='halt_on_error=1:print_stacktrace=1'
        subprocess.run([str(binary)],check=True,env=env)
    if args.report:
        args.report.write_text(json.dumps({'original_sha256':manifest['original_sha256'],
            'cases':32768,'sanitized':args.sanitize,'passed':True,
            'scope':'Ordered original state commands/cache word/binding/vertex alpha/fan; no GL or game parity.'},indent=2)+'\n')
if __name__=='__main__':main()
