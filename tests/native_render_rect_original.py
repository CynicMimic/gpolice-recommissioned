#!/usr/bin/env python3
"""Compare direct rectangles with hash-pinned original49FD04 preparation.

Only this isolated oracle inspects original prepared vertices/triangles. Native
runtime code accepts original scalar arguments and viewport state directly.
"""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile
import pefile
import native_render_line_original as oracle

ROOT=Path(__file__).resolve().parents[1]
PREFIX=oracle.PREFIX.replace('#include "engine_line_variants.h"','#include "engine_rect.h"')
MAIN=r'''
static uint32_t state=0x49fd04;
static uint32_t next(void){state=state*1664525u+1013904223u;return state;}
static float real(uint32_t address){float v;memcpy(&v,hle_ptr(address),4);return v;}
int main(int argc,char **argv) {
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);assert(!ferror(f));fclose(f);
    unsigned compared=0,visible=0,empty=0;char error[256];
    for(unsigned flags=0;flags<8;flags++)for(unsigned test=0;test<8192;test++) {
        gp_engine_rect viewport={(int)(next()%201)-100,(int)(next()%201)-100,
            1+(int)(next()%16384),1+(int)(next()%16384)};
        gp_engine_rectangle_input input={0};
        if(test%8==0) {
            input.x=next();input.y=next();input.width=next();input.height=next();
            viewport.x=(int32_t)next();viewport.y=(int32_t)next();
        } else {
            input.x=(uint32_t)((int)(next()%(viewport.width+201))-100);
            input.y=(uint32_t)((int)(next()%(viewport.height+201))-100);
            input.width=(uint32_t)((int)(next()%20001)-100);input.height=(uint32_t)((int)(next()%20001)-100);
        }
        /* Deterministic clipping/degenerate endpoints supplement fuzzed words. */
        if(test<1024) {
            viewport=(gp_engine_rect){17,-9,640,480};
            const int xs[]={-641,-1,0,1,639,640,641,642};
            const int ys[]={-481,-1,0,1,479,480,481,482};
            const int widths[]={-1,0,1,2,3,639,640,1280};
            const int heights[]={-1,0,1,2,3,479,480,960};
            input.x=(uint32_t)xs[test%8];input.y=(uint32_t)ys[test/8%8];
            input.width=(uint32_t)widths[test/64%8];input.height=(uint32_t)heights[test/128%8];
        }
        for(unsigned i=0;i<3;i++)input.rgba[i]=next()%64;
        input.rgba[3]=test%4==0?0:test%4==1?128:test%4==2?255:next()%256;
        unsigned extend=flags&1,alpha=flags&2;
        gp_engine_rectangle output;assert(gp_engine_decode_rectangle(&input,&viewport,extend,alpha,&output,error,sizeof error));
        MEM32(0x53e0b8)=0x600000;MEM32(0x60000c)=0x601000;
        MEM32(0x601008)=viewport.x;MEM32(0x60100c)=viewport.y;MEM32(0x601018)=viewport.width;MEM32(0x60101c)=viewport.height;
        MEM32(0x57969c)=extend?0xdeadbeef:0;MEM32(0x579604)=alpha?0x80000000:0;
        MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
        MEM32(0x579684)=0;MEM32(0x579688)=0;MEM32(0x579640)=flags&4?0x1234:0;
        MEM8(0x57963c)=(uint8_t)(test%4==0?0:test%4==1?2:test%4==2?8:10);g_fp_top=0;
        eax=input.x;edx=input.y;ebx=input.width;ecx=input.height;
        esi=0x1234;edi=0x5678;ebp=0x9abc;esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
        for(unsigned i=0;i<4;i++)MEM32(esp+4+i*4)=input.rgba[i];
        sub_0049FD04();
        assert(esp==0x700014 && esi==0x1234 && edi==0x5678 && ebp==0x9abc);
        assert(MEM32(0x579684)==output.vertex_count && MEM32(0x579688)==output.index_count/3);
        if(output.vertex_count) {
            assert(!!(MEM8(0x57963c)&8)==output.alpha_blend);
            for(unsigned i=0;i<4;i++) {
                uint32_t a=0x650000+i*32;gp_render_vertex *v=&output.vertices[i];
                if(real(a)!=v->x || real(a+4)!=v->y) {
                    fprintf(stderr,"rectangle mismatch flags%u case%u vertex%u: original%g,%g native%g,%g\n",flags,test,i,real(a),real(a+4),v->x,v->y);abort();
                }
                assert(real(a+8)==v->depth && real(a+12)==v->reciprocal_w && real(a+24)==v->u && real(a+28)==v->v);
                uint32_t colour=(uint32_t)v->rgba[3]<<24|(uint32_t)v->rgba[0]<<16|(uint32_t)v->rgba[1]<<8|v->rgba[2];
                assert(MEM32(a+16)==colour);
            }
            uint32_t triangles=0x660000+4+MEM16(0x660002)*8;
            assert(MEM8(triangles)==3 && MEM16(triangles+2)==2);
            for(unsigned i=0;i<6;i++)assert(MEM16(triangles+4+(i/3)*8+(i%3)*2)==output.indices[i]);
            ++visible;
        } else ++empty;
        ++compared;
    }
    printf("PASS original49FD04: %u cases (%u emitted/%u empty), clipping, endpoint flag, RGB6, alpha, triangles and RET16 ABI\n",compared,visible,empty);
    free(arena);return 0;
}
'''


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--exe',type=Path,required=True)
    p.add_argument('--generated',type=Path,default=ROOT/'generated');p.add_argument('--report',type=Path)
    p.add_argument('--sanitize',action='store_true');args=p.parse_args()
    manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
    if hashlib.sha256(args.exe.read_bytes()).hexdigest()!=manifest['original_sha256']:raise ValueError('Unsupported original executable')
    spec=importlib.util.spec_from_file_location('renderer',ROOT/'scripts/integrate_native_render.py')
    renderer=importlib.util.module_from_spec(spec);spec.loader.exec_module(renderer)
    found=[]
    for path in args.generated.glob('recomp_*.c'):
        for match in oracle.PATTERN.finditer(path.read_text()):
            if int(match[1],16)!=0x49fd04:continue
            original=match[0].replace(renderer.hook(0x49fd04),'')
            original=original.replace('    gp_native_session_require_frame(0x0049FD04u);\n    gp_native_engine_require_primitive(0x0049FD04u);\n','')
            if hashlib.sha256(original.encode()).hexdigest()!=manifest['primitive_entry_source_sha256']['0x0049FD04']:raise ValueError('Changed original rectangle body')
            found.append(original)
    if len(found)!=1:raise ValueError('Missing or duplicated original rectangle body')
    with tempfile.TemporaryDirectory(prefix='gp-rectangle-oracle-') as directory:
        d=Path(directory);source=d/'oracle.c';binary=d/'oracle';data=d/'image.bin'
        source.write_text(PREFIX+found[0]+MAIN);data.write_bytes(pefile.PE(str(args.exe)).get_memory_mapped_image())
        subprocess.run(['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
            '-I'+str(ROOT/'src/render'),'-I'+str(args.generated),'-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(source),str(ROOT/'src/render/engine_rect.c'),'-lm','-o',str(binary)]
            +(['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if args.sanitize else []),check=True)
        result=subprocess.run([str(binary),str(data)],capture_output=True,text=True)
        print(result.stdout,end='');print(result.stderr,end='');result.check_returncode()
    if args.report:args.report.write_text(json.dumps({'original_sha256':manifest['original_sha256'],
        'entry':'0x0049FD04','source_sha256':manifest['primitive_entry_source_sha256']['0x0049FD04'],'cases':65536,
        'result':'passed','scope':'Private original geometry/color/state/ABI oracle; native runtime never consumes legacy packets. No full-game or pixel acceptance.'},indent=2)+'\n')


if __name__=='__main__':main()
