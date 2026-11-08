#!/usr/bin/env python3
"""Compare 49C778 clipping, orientation and opacity with the original routine.

The private oracle alone inspects prepared original vertex data. The native
renderer consumes canonical resources and source arguments directly.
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
PREFIX=oracle.PREFIX.split('void sub_004A0D08')[0]+r'''
void sub_004A0D08(void){abort();}void sub_004A08B8(void){abort();}
void sub_0047F8B8(void){abort();}
void sub_0047F888(void){--MEM16(MEM32(eax)-6);esp+=4;}
static void real_float(uint32_t a,float f){memcpy(hle_ptr(a),&f,4);}
static float read_float(uint32_t a){float f;memcpy(&f,hle_ptr(a),4);return f;}
'''
MAIN=r'''
static uint32_t state=0x491778;
static unsigned next(void){state=state*1664525u+1013904223u;return state;}
int main(int argc,char **argv){
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);assert(!ferror(f));fclose(f);
    char error[256];unsigned compared=0;
    for(unsigned storage=0;storage<2;storage++)for(unsigned flags=0;flags<512;flags++)for(unsigned trial=0;trial<(storage?68u:64u);trial++){
        unsigned tw=32+next()%128,th=16+next()%128;
        unsigned logical_width=storage?th:tw,logical_height=storage?tw:th;
        gp_engine_sprite input={0};input.source_x=(int)(next()%logical_width);input.source_y=(int)(next()%logical_height);
        input.source_width=1+(int)(next()%(logical_width-input.source_x));input.source_height=1+(int)(next()%(logical_height-input.source_y));
        input.x=(int)(next()%180)-60;input.y=(int)(next()%140)-40;
        gp_engine_rect viewport={(int)(next()%100)-50,(int)(next()%100)-50,80,60};
        if(trial>=64) {
            tw=32;th=16;input=(gp_engine_sprite){.source_width=15,.source_height=31};
            viewport=(gp_engine_rect){0,0,639,479};
            const int positions[][2]={{855,85},{10,85},{-4,-8},{632,470}};
            input.x=positions[trial-64][0];input.y=positions[trial-64][1];
        }
        gp_engine_face face;assert(gp_engine_decode_flagged_texture_sprite(&input,&viewport,tw,th,storage?7:0,flags,trial%2,&face,error,sizeof error));
        MEM32(0x53e0b8)=0x601000;MEM32(0x60100c)=0x602000;
        MEM32(0x602008)=viewport.x;MEM32(0x60200c)=viewport.y;MEM32(0x602018)=viewport.width;MEM32(0x60201c)=viewport.height;
        MEM32(0x600000)=0x610000;MEM16(0x610000)=tw;MEM16(0x610002)=th;MEM16(0x610004)=0;MEM8(0x610006)=storage?7:0;MEM16(0x60fffa)=0;
        memset(hle_ptr(0x5429e0),0,72);real_float(0x5429e0+28,(float)tw);real_float(0x5429e0+32,(float)th);
        real_float(0x5694d0+16,(float)tw);real_float(0x5694d0+20,(float)th);
        MEM32(0x579604)=trial%2;MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
        MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;MEM32(0x579684)=0;MEM32(0x579688)=0;
        MEM32(0x579640)=0;MEM8(0x57963c)=0;g_fp_top=0;
        eax=0x600000;edx=input.source_x;ebx=input.source_y;ecx=input.source_width;
        esi=0x1234;edi=0x5678;ebp=0x9abc;esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
        MEM32(esp+4)=input.source_height;MEM32(esp+8)=input.x;MEM32(esp+12)=input.y;MEM32(esp+16)=flags;
        sub_0049C778();
        assert(esp==0x700014 && esi==0x1234 && edi==0x5678 && ebp==0x9abc && !MEM16(0x60fffa));
        assert(MEM32(0x579684)==face.vertex_count);
        for(size_t i=0;i<face.vertex_count;i++){
            uint32_t a=0x650000+(uint32_t)i*32;gp_render_vertex *v=&face.vertices[i];
            if(read_float(a)!=v->x || read_float(a+4)!=v->y || fabsf(read_float(a+24)-v->u)>1e-7f || fabsf(read_float(a+28)-v->v)>1e-7f){
                fprintf(stderr,"Mismatch storage=%u flags=%x trial=%u vertex=%zu: original %g,%g uv%g,%g native%g,%g uv%g,%g\n",storage,flags,trial,i,read_float(a),read_float(a+4),read_float(a+24),read_float(a+28),v->x,v->y,v->u,v->v);abort();
            }
            assert(read_float(a+8)==v->depth && read_float(a+12)==v->reciprocal_w);
            assert(MEM32(a+16)==((uint32_t)v->rgba[3]<<24|0xffffff));
        }
        ++compared;
    }
    printf("PASS original 49C778: %u clipped/storage-transposed/caller-oriented/opacity cases; ABI and resource pins preserved\n",compared);
    free(arena);return 0;
}
'''

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--exe',type=Path,required=True)
    p.add_argument('--generated',type=Path,default=ROOT/'generated');p.add_argument('--report',type=Path)
    p.add_argument('--sanitize',action='store_true');a=p.parse_args()
    manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
    if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=manifest['original_sha256']:raise ValueError('Unsupported original executable')
    spec=importlib.util.spec_from_file_location('renderer',ROOT/'scripts/integrate_native_render.py');renderer=importlib.util.module_from_spec(spec);spec.loader.exec_module(renderer)
    found=[]
    for path in a.generated.glob('recomp_*.c'):
        for match in oracle.PATTERN.finditer(path.read_text()):
            if int(match[1],16)!=0x49c778:continue
            original=match[0].replace(renderer.hook(0x49c778),'')
            original=original.replace('    gp_native_session_require_frame(0x0049C778u);\n    gp_native_engine_require_primitive(0x0049C778u);\n','')
            if hashlib.sha256(original.encode()).hexdigest()!=manifest['primitive_entry_source_sha256']['0x0049C778']:raise ValueError('Changed original sprite body')
            found.append(original)
    if len(found)!=1:raise ValueError('Missing or duplicated original sprite body')
    with tempfile.TemporaryDirectory(prefix='gp-sprite-oracle-') as directory:
        d=Path(directory);source=d/'oracle.c';binary=d/'oracle';data=d/'image.bin'
        source.write_text(PREFIX+found[0]+MAIN);data.write_bytes(pefile.PE(str(a.exe)).get_memory_mapped_image())
        subprocess.run(['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
            '-I'+str(ROOT/'src/render'),'-I'+str(a.generated),'-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(source),str(ROOT/'src/render/engine_sprite.c'),'-lm','-o',str(binary)]
            +(['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if a.sanitize else []),check=True)
        result=subprocess.run([str(binary),str(data)],capture_output=True,text=True);print(result.stdout,end='');print(result.stderr,end='');result.check_returncode()
    if a.report:a.report.write_text(json.dumps({'original_sha256':manifest['original_sha256'],'entry':'0x0049C778','cases':67584,'result':'passed',
        'scope':'Physical source storage bit1 and all512 caller flags; includes actual15x31 crop/offscreen case. Private original geometry oracle, no full-game acceptance.'},indent=2)+'\n')
if __name__=='__main__':main()
