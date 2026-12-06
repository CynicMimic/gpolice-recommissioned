#!/usr/bin/env python3
"""Bounded original-code comparison for four OEM textured polygon entries."""
from lifted_fixture_abi import update_archived_body
import argparse
import hashlib
import ast
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
ENTRIES=(0x499138,0x499608,0x49b5e4,0x49b5f4)
tree=ast.parse((ROOT/'tests/native_render_line_original.py').read_text())
PREFIX=next(node.value.value for node in tree.body if isinstance(node,ast.Assign)
    and any(isinstance(target,ast.Name) and target.id=='PREFIX' for target in node.targets))
PREFIX=PREFIX.replace('#include "engine_line_variants.h"','#include "engine_textured_variants.h"')
MAIN=r'''
static unsigned seed=0x499138;
static unsigned rng(void){seed=seed*1664525u+1013904223u;return seed;}
static const uint32_t entries[]={0x499138,0x499608,0x49b5e4,0x49b5f4};
static void (*const bodies[])(void)={sub_00499138,sub_00499608,sub_0049B5E4,sub_0049B5F4};
static float read_float(uint32_t at){float value;memcpy(&value,hle_ptr(at),4);return value;}
static void write_float(uint32_t at,float value){memcpy(hle_ptr(at),&value,4);}
int main(void){
    void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    unsigned cases=0,vertices=0;
    for(unsigned family=0;family<4;family++)for(unsigned trial=0;trial<2048;trial++){
        unsigned count=3+rng()%30,slot=3,texture_index=2;
        gp_engine_view view={reader,NULL,0,640,480,320,240,0,1,1000};
        view.origin_x=(int)(rng()%800)-150;view.origin_y=(int)(rng()%600)-150;
        view.depth_bias=(int)(rng()%31)-15;
        if(trial%4==0){view.depth_bias=150625;view.far_depth=2147483648.f;}
        MEM32(0x5429d0)=view.origin_x;MEM32(0x5429d4)=view.origin_y;
        MEM32(0x53e010)=view.depth_bias;MEM32(0x588afc)=view.width;MEM32(0x588b00)=view.height;
        MEM32(0x53e000)=0x600000;MEM16(0x600000)=count;
        MEM32(0x53e020)=0x620000;MEM16(0x600504)=texture_index;
        uint32_t record=0x5429e0+texture_index*72;
        MEM32(record)=0x640000;
        MEM32(record+0x44)=slot;
        MEM32(0x5694d0+slot*24+8)=0x630000;
        write_float(record+0x2c,1.f/255.f);write_float(record+0x30,1.f/255.f);
        write_float(record+0x3c,0);write_float(record+0x40,0);
        MEM32(0x53e01c)=rng()%256;MEM32(0x53e00c)=rng()%256;MEM32(0x53e004)=rng()%256;
        MEM32(0x579608)=rng()%256;MEM32(0x579604)=trial%2;
        MEM32(0x525724)=0x600700;MEM32(0x600708)=460;
        MEM32(0x53e018)=0x600800;MEM16(0x60084a)=4096;
        MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
        MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
        MEM32(0x579684)=0;MEM32(0x579688)=0;
        MEM32(0x579640)=0;MEM32(0x57963c)=0;
        MEM32(0x579644)=0;MEM32(0x5796a0)=0;
        for(unsigned i=0;i<count;i++){
            unsigned index=count-1-i;
            MEM16(0x600002+count*2+i*2)=index;
            MEM16(0x600008+count*4+i*4)=rng()%65536;
            MEM16(0x60000a+count*4+i*4)=rng()%65536;
            int16_t x=(int16_t)((int)(rng()%1600)-800),y=(int16_t)((int)(rng()%1200)-600);
            unsigned z=50+rng()%900;
            MEM32(0x620000+index*32)=(uint16_t)x|(uint32_t)(uint16_t)y<<16;
            MEM32(0x620000+index*32+0x1a)=z<<16;
        }
        gp_engine_textured_variant decoded;char error[256];
        assert(gp_engine_decode_textured_variant(&view,entries[family],0x600500,&decoded,error,sizeof error));
        eax=0x600500;ebx=0x11223344;ecx=0x22334455;edx=0x33445566;
        esi=0x44556677;edi=0x55667788;ebp=0x66778899;esp=0x700000;
        MEM32(esp)=RECOMP_RETADDR;g_fp_top=0;g_fpu_cw=0x037f;
        bodies[family]();
        assert(esp==0x700004&&ebx==0x11223344&&ecx==0x22334455&&
               esi==0x44556677&&edi==0x55667788&&ebp==0x66778899);
        assert(g_fp_top==0&&g_fpu_cw==0x037f);
        assert(MEM32(0x579684)==count&&MEM32(0x579678)==0x650000+count*32);
        for(unsigned i=0;i<count;i++){
            uint32_t at=0x650000+i*32;gp_render_vertex *v=&decoded.face.vertices[i];
            float original_x=read_float(at),original_y=read_float(at+4);
            float original_z=read_float(at+8),original_rhw=read_float(at+12);
            float original_u=read_float(at+24),original_v=read_float(at+28);
            uint32_t packed=(uint32_t)v->rgba[3]<<24|(uint32_t)v->rgba[0]<<16|
                (uint32_t)v->rgba[1]<<8|v->rgba[2];
            if(original_x!=v->x||original_y!=v->y||
               fabsf(original_rhw-v->reciprocal_w*28.75f)>2e-6f||
               fabsf(original_u-v->u)>2e-7f||fabsf(original_v-v->v)>2e-7f||
               MEM32(at+16)!=packed||
               fabsf(v->depth-(float)((double)view.far_depth/(view.far_depth-view.near_depth)*(1.0-view.near_depth/original_z)))>2e-7f){
                fprintf(stderr,"Mismatch entry%08x trial%u vertex%u original xy%g,%g z%g rhw%g uv%g,%g rgba%08x native xy%g,%g rhw%g uv%g,%g rgba%08x\n",
                    entries[family],trial,i,original_x,original_y,original_z,original_rhw,
                    original_u,original_v,MEM32(at+16),v->x,v->y,v->reciprocal_w,
                    v->u,v->v,packed);abort();
            }
        }
        cases++;vertices+=count;
    }
    printf("PASS OEM textured variants: %u cases, %u vertices; source geometry, UV, tint, opacity, projected depth and ABI\n",cases,vertices);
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
                if entry in generated:raise ValueError(f'Duplicate generated original {entry:08x}')
                generated[entry]=match[0]
    bodies=[]
    for entry in (0x49bc80,)+ENTRIES:
        body=(local/f'{entry:08x}.c').read_text()
        body=body.replace(f'    gp_native_session_require_frame(0x{entry:08X}u);\n','')
        body=body.replace(f'    gp_native_engine_require_primitive(0x{entry:08X}u);\n','')
        body=update_archived_body(body,entry)
        expected=manifest['primitive_entry_source_sha256'].get(f'0x{entry:08X}')
        if expected and hashlib.sha256(body.encode()).hexdigest()!=expected:
            raise ValueError(f'Original source changed: {entry:08x}')
        current=generated.get(entry,'')
        current=current.replace(f'    if (gp_native_textured_variant_entry(0x{entry:08X}u, eax)) {{ esp += 4; RECOMP_RETURN(); }}\n','')
        current=current.replace(f'    gp_native_session_require_frame(0x{entry:08X}u);\n','')
        current=current.replace(f'    gp_native_engine_require_primitive(0x{entry:08X}u);\n','')
        if body!=current:
            raise ValueError(f'Extract differs from generated source: {entry:08x}')
        bodies.append(body)
    with tempfile.TemporaryDirectory(prefix='gp-textured-oracle-') as d:
        d=Path(d);source=d/'oracle.c';native=d/'native.o';binary=d/'oracle'
        source.write_text(PREFIX+'\n'.join(bodies)+MAIN)
        flags=['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if args.sanitize else []
        subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-O1','-UNDEBUG',
            '-I'+str(ROOT/'src/render'),'-c',str(ROOT/'src/render/engine_textured_variants.c'),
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
        args.report.write_text(json.dumps({
            'original_sha256':manifest['original_sha256'],
            'source_entries':{f'0x{entry:08X}':manifest['primitive_entry_source_sha256'].get(f'0x{entry:08X}') for entry in ENTRIES},
            'cases':8192,'vertices':146216,'passed':True,'sanitized':args.sanitize,
            'scope':'Original prepared geometry, UV, tint, opacity and ABI; no material-state or raster parity.'
        },indent=2)+'\n')
if __name__=='__main__':main()
