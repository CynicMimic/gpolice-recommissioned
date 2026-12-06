#!/usr/bin/env python3
"""Compare source-native auxiliary quads with two pinned OEM C bodies.

Prepared legacy geometry is inspected only in this isolated test oracle.
"""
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
EXE_SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
PINS={0x49efc8:'70aa4ffdf2cf47ffd637973b1029f723e1c3ee7851e6413883d10eb18ffe03d8',
      0x4a00cc:'9bbeb3a4709358a9ad495e1a10ec792b6d755164b53edfa694f7e194e8cb2ced'}
PREFIX=oracle.PREFIX.replace('#include "engine_line_variants.h"','#include "engine_aux_primitives.h"')
PREFIX += r'''
/* The lifted x86 FILD qword reads a four-byte-aligned stack temporary.
 * A host uint64_t lvalue would require eight-byte alignment under C/UBSan.
 * Copy the same eight bytes, retaining the original little-endian value. */
static uint64_t original_packed_u64(uint32_t address){
    uint64_t value;
    memcpy(&value,(const void *)ADDR(address),sizeof value);
    return value;
}
'''
MAIN=r'''
static uint32_t random_state=0x49efc8;
static uint32_t next(void){random_state=random_state*1664525u+1013904223u;return random_state;}
static float real(uint32_t address){float v;memcpy(&v,hle_ptr(address),4);return v;}
int main(int argc,char **argv){
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);assert(!ferror(f));fclose(f);
    unsigned compared=0,visible=0,empty=0;char error[256];
    for(unsigned family=0;family<2;family++)for(unsigned flags=0;flags<8;flags++)for(unsigned test=0;test<8192;test++){
        gp_engine_rect viewport={(int)(next()%201)-100,(int)(next()%201)-100,1+(int)(next()%16384),1+(int)(next()%16384)};
        gp_engine_aux_input input={.entry=family?0x4a00cc:0x49efc8};
        if(!family){
            for(unsigned i=0;i<4;i++)input.points[i]=next();
            for(unsigned i=0;i<3;i++)input.arguments[i]=next();
            if(test%8)input.arguments[0]%=256;
            input.arguments[2]=test%4==0?0:test%4==1?128:test%4==2?255:next();
            if(test%4==0){viewport.x=(int32_t)next();viewport.y=(int32_t)next();}
        }else{
            input.x=(uint32_t)((int)(next()%(viewport.width+201))-100);
            input.y=(uint32_t)((int)(next()%(viewport.height+201))-100);
            input.width=(uint32_t)((int)(next()%20001)-100);input.height=(uint32_t)((int)(next()%20001)-100);
            if(test%8==0){input.x=next();input.y=next();input.width=next();input.height=next();viewport.x=(int32_t)next();viewport.y=(int32_t)next();}
            if(test<1024){
                viewport=(gp_engine_rect){17,-9,640,480};
                const int xs[]={-641,-1,0,1,639,640,641,642},ys[]={-481,-1,0,1,479,480,481,482};
                const int widths[]={-1,0,1,2,3,639,640,1280},heights[]={-1,0,1,2,3,479,480,960};
                input.x=(uint32_t)xs[test%8];input.y=(uint32_t)ys[test/8%8];
                input.width=(uint32_t)widths[test/64%8];input.height=(uint32_t)heights[test/128%8];
            }
            for(unsigned i=0;i<6;i++)input.arguments[i]=next()%64;
            input.arguments[6]=test%2?next()|1:0;
            input.arguments[7]=test%4==0?0:test%4==1?128:test%4==2?255:next()%256;
        }
        unsigned extend=flags&1,alpha=flags&2;
        gp_engine_aux_primitive output;assert(gp_engine_decode_aux(&input,&viewport,extend,alpha,&output,error,sizeof error));
        MEM32(0x53e0b8)=0x600000;MEM32(0x60000c)=0x601000;
        MEM32(0x601008)=viewport.x;MEM32(0x60100c)=viewport.y;MEM32(0x601018)=viewport.width;MEM32(0x60101c)=viewport.height;
        MEM32(0x57969c)=extend?0xdeadbeef:0;MEM32(0x579604)=alpha?0x80000000:0;
        MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
        MEM32(0x579684)=0;MEM32(0x579688)=0;MEM32(0x579640)=flags&4?0x1234:0;
        MEM8(0x57963c)=(uint8_t)(test%4==0?0:test%4==1?2:test%4==2?8:10);g_fp_top=0;
        if(family){eax=input.x;edx=input.y;ebx=input.width;ecx=input.height;}
        else{for(unsigned i=0;i<4;i++)MEM32(0x602000+i*4)=input.points[i];eax=0x602000;edx=0x602004;ebx=0x602008;ecx=0x60200c;}
        esi=0x1234;edi=0x5678;ebp=0x9abc;esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
        for(unsigned i=0;i<(family?8:3);i++)MEM32(esp+4+i*4)=input.arguments[i];
        if(family)sub_004A00CC();else sub_0049EFC8();
        assert(esp==0x700000+(family?36:16)&&esi==0x1234&&edi==0x5678&&ebp==0x9abc);
        assert(MEM32(0x579684)==output.vertex_count&&MEM32(0x579688)==output.index_count/3);
        if(output.vertex_count){
            assert(!MEM32(0x579640));assert(!!(MEM8(0x57963c)&8)==output.alpha_blend);
            for(unsigned i=0;i<4;i++){
                uint32_t a=0x650000+i*32;gp_render_vertex *v=&output.vertices[i];
                if(real(a)!=v->x||real(a+4)!=v->y){fprintf(stderr,"aux mismatch %08x flags%u case%u vertex%u: original%g,%g native%g,%g\n",input.entry,flags,test,i,real(a),real(a+4),v->x,v->y);abort();}
                assert(real(a+8)==v->depth&&real(a+12)==v->reciprocal_w&&real(a+24)==v->u&&real(a+28)==v->v);
                uint32_t colour=(uint32_t)v->rgba[3]<<24|(uint32_t)v->rgba[0]<<16|(uint32_t)v->rgba[1]<<8|v->rgba[2];
                assert(MEM32(a+16)==colour);
            }
            uint32_t triangles=0x660000+4+MEM16(0x660002)*8;
            assert(MEM8(triangles)==3&&MEM16(triangles+2)==2);
            for(unsigned i=0;i<6;i++)assert(MEM16(triangles+4+(i/3)*8+(i%3)*2)==output.indices[i]);
            ++visible;
        }else ++empty;
        ++compared;
    }
    printf("PASS original49EFC8/4A00CC: %u cases (%u emitted/%u empty), packed point/origin conversion, gradient clipping, colours, state, triangles and ABI\n",compared,visible,empty);
    free(arena);return 0;
}
'''

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe',type=Path,required=True);parser.add_argument('--generated',type=Path,default=ROOT/'generated')
    parser.add_argument('--report',type=Path);parser.add_argument('--sanitize',action='store_true');args=parser.parse_args()
    if hashlib.sha256(args.exe.read_bytes()).hexdigest()!=EXE_SHA:raise ValueError('Unsupported original executable')
    spec=importlib.util.spec_from_file_location('renderer',ROOT/'scripts/integrate_native_render.py')
    renderer=importlib.util.module_from_spec(spec);spec.loader.exec_module(renderer)
    found={}
    for path in args.generated.glob('recomp_*.c'):
        for match in oracle.PATTERN.finditer(path.read_text()):
            entry=int(match[1],16)
            if entry not in PINS:continue
            source=match[0].replace(renderer.hook(entry),'')
            source=source.replace(f'    gp_native_session_require_frame(0x{entry:08X}u);\n    gp_native_engine_require_primitive(0x{entry:08X}u);\n','')
            if entry in found or hashlib.sha256(source.encode()).hexdigest()!=PINS[entry]:raise ValueError('Changed or duplicated original auxiliary body')
            found[entry]=source
    if set(found)!=set(PINS):raise ValueError('Missing original auxiliary body')
    # Match the source hash before changing only the host representation of
    # original x86 packed reads in this private oracle.
    body=found[0x49efc8]
    packed='MEM64(esp)'
    if body.count(packed)!=8:raise ValueError('Unexpected original packed-load count')
    found[0x49efc8]=body.replace(packed,'original_packed_u64(esp)')
    with tempfile.TemporaryDirectory(prefix='gp-aux-oracle-') as directory:
        d=Path(directory);source=d/'oracle.c';binary=d/'oracle';data=d/'image.bin'
        source.write_text(PREFIX+'\n'.join(found.values())+MAIN);data.write_bytes(pefile.PE(str(args.exe)).get_memory_mapped_image())
        subprocess.run(['cc','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
            '-I'+str(ROOT/'src/render'),'-I'+str(args.generated),'-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(source),str(ROOT/'src/render/engine_aux_primitives.c'),'-lm','-o',str(binary)]
            +(['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if args.sanitize else []),check=True)
        result=subprocess.run([str(binary),str(data)],env=dict(os.environ,
            ASAN_OPTIONS='detect_leaks=0:abort_on_error=1',
            UBSAN_OPTIONS='halt_on_error=1:print_stacktrace=1'),capture_output=True,text=True)
        print(result.stdout,end='');print(result.stderr,end='');result.check_returncode()
    report={'passed':True,'sanitized':args.sanitize,'original_sha256':EXE_SHA,'source_sha256':{f'0x{k:08X}':v for k,v in PINS.items()},
            'cases':131072,'scope':'Original geometry/colour/state/ABI oracle. Native runtime never reads legacy prepared data. No game acceptance.'}
    if args.report:args.report.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
