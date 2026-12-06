#!/usr/bin/env python3
"""Compare native line preparation with actual original lifted functions.

The isolated oracle may inspect original prepared vertex output. The native
implementation receives only original engine arguments and checked scene data;
it never consumes or translates the old graphics vertex/command buffers.
"""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import tempfile
import pefile

ROOT=Path(__file__).resolve().parents[1]
ENTRIES=(0x495020,0x495568,0x4958A0,0x4960BC,0x495274,0x495CA8)
PATTERN=re.compile(r'^void sub_([0-9A-F]+)\(void\) \{.*?^\}',re.M|re.S)
PREFIX=r'''
#define RECOMP_GENERATED_CODE
#include "win32hle.h"
#include "engine_line_variants.h"
#include "engine_lines.h"
#include "recomp_funcs.h"
#include <assert.h>
uint32_t g_eax,g_ecx,g_edx,g_esp,g_ebx,g_esi,g_edi,g_ebp;
recomp_fp_t g_st[8];int g_fp_top;uint16_t g_fpu_cw=0x037f;
uint16_t g_seg_cs,g_seg_ds,g_seg_es,g_seg_fs,g_seg_gs,g_seg_ss;
uint32_t g_fs_base,g_gs_base,g_cur_func;
ptrdiff_t g_mem_base;
uint32_t g_icall_trace[ICALL_TRACE_SIZE],g_icall_from[ICALL_TRACE_SIZE],g_icall_trace_idx,g_icall_count;
recomp_func_t recomp_lookup(uint32_t va){(void)va;abort();}
recomp_func_t recomp_lookup_manual(uint32_t va){(void)va;return NULL;}
recomp_func_t recomp_lookup_import(uint32_t va){(void)va;return NULL;}
void recomp_dump_trace(const char *why){fprintf(stderr,"Unexpected trace: %s\n",why);abort();}
void sub_004A0D08(void){abort();}void sub_004A08B8(void){abort();}
int gp_native_engine_view(gp_engine_view *view){(void)view;return 0;}
const char *gp_render_error(void){return "Unexpected renderer call in pure oracle";}
int gp_render_lines(gp_render_class kind,const gp_render_vertex *vertices,size_t count){(void)kind;(void)vertices;(void)count;abort();}
int gp_render_draw(gp_render_class kind,uint32_t texture,const gp_render_vertex *vertices,size_t count,const uint32_t *indices,size_t index_count){
    (void)kind;(void)texture;(void)vertices;(void)count;(void)indices;(void)index_count;abort();
}
static int reader(void *unused,uint32_t a,void *out,size_t size){
    (void)unused;if(a>0x800000 || size>0x800000-a)return 0;
    memcpy(out,hle_ptr(a),size);return 1;
}
'''
MAIN=r'''
static unsigned random_state=0x741192;
static unsigned next(void){random_state=random_state*1664525u+1013904223u;return random_state;}
static const uint32_t entries[]={0x495020,0x495568,0x4958a0,0x4960bc,0x495274,0x495ca8};
static void (*const functions[])(void)={sub_00495020,sub_00495568,sub_004958A0,sub_004960BC,sub_00495274,sub_00495CA8};
int main(int argc,char **argv) {
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);assert(!ferror(f));fclose(f);
    gp_engine_view view={reader,NULL,0x5419cc,640,480,320,240,0,1,1000};
    for(unsigned i=0;i<768;i++)MEM8(view.palette+i)=(uint8_t)(i%64);
    char error[256];unsigned compared=0;
    for(unsigned family=0;family<6;family++)for(unsigned test=0;test<4096;test++) {
        MEM32(0x53e0b8)=0x600000;MEM32(0x60000c)=0x601000;
        MEM32(0x601008)=next();MEM32(0x60100c)=next();
        MEM32(0x5429d0)=view.origin_x;MEM32(0x5429d4)=view.origin_y;
        MEM32(0x588afc)=640;MEM32(0x579604)=test%2;
        MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
        MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
        MEM32(0x579684)=0;MEM32(0x579688)=0;
        MEM32(0x579640)=0;MEM8(0x57963c)=0;g_fp_top=0;
        gp_engine_line_variant_input input={0};input.entry=entries[family];
        input.x0=next();input.y0=next();input.x1=next();input.y1=next();
        input.argument_count=family>=4?4:(family%2)?7:2;
        for(size_t j=0;j<input.argument_count;j++)input.arguments[j]=next()%256;
        if(test%4==0)input.arguments[input.argument_count-1]=255;
        gp_engine_line_variant line={0};
        if(family<4)assert(gp_engine_decode_line_variant(&view,&input,&line,error,sizeof error));
        else {
            gp_engine_line rgb={.x0=(int32_t)input.x0,.y0=(int32_t)input.y0,
                .x1=(int32_t)input.x1,.y1=(int32_t)input.y1,
                .origin_x=(int16_t)MEM32(0x601008),.origin_y=(int16_t)MEM32(0x60100c),
                .width=640,.centre_x=view.origin_x,.centre_y=view.origin_y,
                .away_offset=-1,.thick=family==5};
            for(unsigned j=0;j<4;j++)rgb.rgba[j]=(uint8_t)input.arguments[j];
            gp_engine_face face;assert(gp_engine_decode_line(&rgb,&face,error,sizeof error));
            assert(face.vertex_count<=4);memcpy(line.vertices,face.vertices,sizeof line.vertices);
            line.vertex_count=face.vertex_count;line.alpha_blend=MEM32(0x579604) && rgb.rgba[3]!=255;
        }
        g_eax=input.x0;g_edx=input.y0;g_ebx=input.x1;g_ecx=input.y1;
        g_esi=0x1234;g_edi=0x5678;g_ebp=0x9abc;g_esp=0x700000;
        MEM32(g_esp)=RECOMP_RETADDR;
        for(size_t j=0;j<input.argument_count;j++)MEM32(g_esp+4+(uint32_t)j*4)=input.arguments[j];
        functions[family]();
        assert(g_esp==0x700000+4+input.argument_count*4);
        assert(g_esi==0x1234 && g_edi==0x5678 && g_ebp==0x9abc);
        assert(MEM32(0x579684)==line.vertex_count && !!(MEM8(0x57963c)&8)==line.alpha_blend);
        for(size_t j=0;j<line.vertex_count;j++) {
            uint32_t a=0x650000+(uint32_t)j*32;gp_render_vertex *v=&line.vertices[j];
            float x,y,depth,rhw;memcpy(&x,hle_ptr(a),4);memcpy(&y,hle_ptr(a+4),4);
            memcpy(&depth,hle_ptr(a+8),4);memcpy(&rhw,hle_ptr(a+12),4);
            uint32_t colour=MEM32(a+16);
            assert(x==v->x && y==v->y && depth==v->depth && rhw==v->reciprocal_w);
            assert((colour>>24)==v->rgba[3] && ((colour>>16)&255)==v->rgba[0]);
            assert(((colour>>8)&255)==v->rgba[1] && (colour&255)==v->rgba[2]);
        }
        ++compared;
    }
    printf("Original line preparation: %u cases across six callbacks passed\n",compared);
    free(arena);return 0;
}
'''

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe',type=Path,required=True)
    parser.add_argument('--generated',type=Path,default=ROOT/'generated')
    parser.add_argument('--report',type=Path)
    args=parser.parse_args()
    manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
    if hashlib.sha256(args.exe.read_bytes()).hexdigest()!=manifest['original_sha256']:
        raise ValueError('Unsupported original executable')
    found={}
    spec=importlib.util.spec_from_file_location('native_renderer_integrator',ROOT/'scripts/integrate_native_render.py')
    renderer=importlib.util.module_from_spec(spec);spec.loader.exec_module(renderer)
    for path in args.generated.glob('recomp_*.c'):
        for match in PATTERN.finditer(path.read_text()):
            entry=int(match[1],16)
            if entry not in ENTRIES:continue
            original=match[0]
            # A renderer guard is allowed, but the oracle executes the exact
            # original body with no native adapter or graphics submission.
            guard=f'    gp_native_engine_require_primitive(0x{entry:08X}u);\n'
            original=original.replace(guard,'').replace(renderer.hook(entry),'')
            if hashlib.sha256(original.encode()).hexdigest()!=manifest['primitive_entry_source_sha256'][f'0x{entry:08X}']:
                raise ValueError(f'Changed original line body {entry:08X}')
            if entry in found:raise ValueError('Duplicate original line body')
            found[entry]=original
    if set(found)!=set(ENTRIES):raise ValueError('Missing original line body')
    with tempfile.TemporaryDirectory(prefix='gp-line-oracle-') as directory:
        directory=Path(directory);source=directory/'oracle.c';binary=directory/'oracle';data=directory/'image.bin'
        source.write_text(PREFIX+'\n'.join(found[e] for e in ENTRIES)+MAIN)
        data.write_bytes(pefile.PE(str(args.exe)).get_memory_mapped_image())
        subprocess.run(['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
            '-I'+str(ROOT/'src/render'),'-I'+str(args.generated),'-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(source),str(ROOT/'src/render/engine_line_variants.c'),str(ROOT/'src/render/engine_lines.c'),'-lm','-o',str(binary)],check=True)
        result=subprocess.run([str(binary),str(data)],capture_output=True,text=True)
        print(result.stdout,end='');print(result.stderr,end='');result.check_returncode()
    if args.report:args.report.write_text(json.dumps({'original_sha256':manifest['original_sha256'],
        'entries':[f'0x{e:08X}' for e in ENTRIES],'cases':24576,'result':'passed',
        'scope':'Private original C oracle; no game, pixel, hardware or mission acceptance.'},indent=2)+'\n')
if __name__=='__main__':main()
