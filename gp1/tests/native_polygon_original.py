#!/usr/bin/env python3
"""Compare six native nontextured polygon decoders against pinned OEM bodies.

Only this private oracle reads original prepared graphics data. Runtime code
consumes source polygons/edges, source vertices and source lighting directly.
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
ENTRIES=(0x496530,0x4968ac,0x497368,0x49777c,0x497bac,0x497fd4)
PREFIX=oracle.PREFIX.replace('#include "engine_line_variants.h"','#include "engine_polygon_variants.h"')
MAIN=r'''
static uint32_t state=0x496530;
static unsigned next(void){state=state*1664525u+1013904223u;return state;}
static float real(uint32_t at){float value;memcpy(&value,hle_ptr(at),4);return value;}
static const uint32_t entries[]={0x496530,0x4968ac,0x497368,0x49777c,0x497bac,0x497fd4};
static void (*const functions[])(void)={sub_00496530,sub_004968AC,sub_00497368,sub_0049777C,sub_00497BAC,sub_00497FD4};
int main(int argc,char **argv){
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);assert(!ferror(f));fclose(f);
    gp_engine_view view={reader,NULL,0x5419cc,640,480,320,240,0,1,1000};
    char error[256];unsigned compared=0,emitted=0,total_vertices=0;
    for(unsigned family=0;family<6;family++)for(unsigned trial=0;trial<4096;trial++){
        unsigned n=family<4?trial%65:3+next()%30;
        unsigned index=next()%256;
        view.origin_x=(int)(next()%1000)-200;view.origin_y=(int)(next()%800)-200;view.depth_bias=(int)(next()%41)-20;
        MEM32(0x5429d0)=view.origin_x;MEM32(0x5429d4)=view.origin_y;MEM32(0x53e010)=view.depth_bias;
        MEM32(0x588afc)=view.width;MEM32(0x588b00)=view.height;
        MEM32(0x525724)=0x600000;MEM32(0x600008)=460;
        MEM32(0x53e018)=0x600100;MEM16(0x60014a)=4096;
        MEM32(0x53e000)=0x600200;MEM32(0x53e020)=0x620000;MEM32(0x53e008)=next()%257;
        MEM16(0x600200)=n;MEM16(0x600202+4*n)=index;
        MEM32(0x600500)=0x610000;MEM8(0x600504)=index;
        for(unsigned c=0;c<3;c++)MEM8(view.palette+index*3+c)=(uint8_t)(next()%64);
        for(unsigned i=0;i<n;i++){
            unsigned vi=(n-1-i)*2;MEM16(0x600202+2*n+2*i)=vi;
            int16_t x=(int16_t)((int)(next()%1600)-800),y=(int16_t)((int)(next()%1600)-800),z=(int16_t)(50+next()%900);
            MEM32(0x620000+vi*32)=(uint16_t)x|(uint32_t)(uint16_t)y<<16;
            MEM32(0x620000+vi*32+0x1a)=(uint32_t)(uint16_t)z<<16;
            if(i<32)MEM16(0x53dd30+i*2)=(uint16_t)(next()%17);
            uint32_t edge=0x610000+i*24,a=0x620000+i*32,b=0x620000+((i+1)%n)*32;
            uint32_t aa=0x630000+i*24,ab=aa+12;
            MEM32(edge)=i+1<n?edge+24:0;
            if(next()&1){uint32_t swap=a;a=b;b=swap;swap=aa;aa=ab;ab=swap;}
            MEM32(edge+4)=a;MEM32(edge+8)=b;MEM32(edge+12)=aa;MEM32(edge+16)=ab;
            MEM32(aa+8)=next()%1048577;MEM32(ab+8)=next()%1048577;
            if(family>=4){
                MEM32(0x620000+i*32)=(uint16_t)x|(uint32_t)(uint16_t)y<<16;
                MEM32(0x620000+i*32+0x1a)=(uint32_t)(uint16_t)z<<16;
            }
        }
        MEM32(0x579604)=trial%2;MEM32(0x579608)=next()%256;
        MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
        MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
        MEM32(0x579684)=7;MEM32(0x579688)=5;MEM32(0x579640)=trial%3?0:99;
        MEM32(0x5429c8)=27;MEM8(0x57963c)=(trial%4?2:0)|((trial%2 && trial%3)?8:0);g_fp_top=0;
        gp_engine_polygon_variant decoded;
        if(!gp_engine_decode_polygon_variant(&view,entries[family],0x600500,&decoded,error,sizeof error)){
            fprintf(stderr,"Decoder rejected family%u trial%u: %s\n",family,trial,error);abort();
        }
        eax=0x600500;ebx=0x11223344;ecx=0x22334455;edx=0x33445566;esi=0x44556677;edi=0x55667788;ebp=0x66778899;
        esp=0x700000;MEM32(esp)=RECOMP_RETADDR;functions[family]();
        assert(esp==0x700004 && ebx==0x11223344 && ecx==0x22334455 && esi==0x44556677 && edi==0x55667788 && ebp==0x66778899);
        if(family<4)assert(edx==0x33445566);
        assert(g_fp_top==0 && g_fpu_cw==0x037f);
        gp_engine_face *face=&decoded.face;
        assert(MEM32(0x579684)==7+face->vertex_count && MEM32(0x579688)==5+face->index_count/3);
        assert(MEM32(0x579678)==0x650000+face->vertex_count*32);
        for(size_t i=0;i<face->vertex_count;i++){
            uint32_t at=0x650000+(uint32_t)i*32;gp_render_vertex *v=&face->vertices[i];
            uint32_t rgba=(uint32_t)v->rgba[3]<<24|(uint32_t)v->rgba[0]<<16|(uint32_t)v->rgba[1]<<8|v->rgba[2];
            float z=real(at+8),rhw=real(at+12),expected_depth=(float)(1000.0/999.0*(1.0-1.0/z));
            if(real(at)!=v->x || real(at+4)!=v->y || MEM32(at+16)!=rgba || fabsf(rhw-v->reciprocal_w*28.75f)>1e-6f || fabsf(v->depth-expected_depth)>1e-7f){
                fprintf(stderr,"Mismatch family%u trial%u vertex%zu: original%g,%g,z%g,rhw%g,rgba%08x native%g,%g,depth%g,rhw%g,rgba%08x\n",
                    family,trial,i,real(at),real(at+4),z,rhw,MEM32(at+16),v->x,v->y,v->depth,v->reciprocal_w,rgba);abort();
            }
            assert(real(at+24)==v->u && real(at+28)==v->v);
        }
        if(face->vertex_count){
            assert(!!(MEM8(0x57963c)&2)==decoded.gouraud);
            assert(!!(MEM8(0x57963c)&8)==decoded.alpha_blend);
            uint32_t packet=0x660000;assert(MEM8(packet)==8 && MEM8(packet+1)==8);
            packet+=4+MEM16(packet+2)*8;
            assert(MEM8(packet)==3 && MEM8(packet+1)==8 && MEM16(packet+2)==face->index_count/3);
            for(size_t i=0;i<face->index_count/3;i++)for(unsigned j=0;j<3;j++)assert(MEM16(packet+4+i*8+j*2)==face->indices[i*3+j]+7);
            ++emitted;total_vertices+=(unsigned)face->vertex_count;
        }
        ++compared;
    }
    printf("PASS six original polygons: %u cases, %u emitted, %u vertices; positions/lighting/opacity/depth mapping/fan indices/ABI\n",compared,emitted,total_vertices);
    free(arena);return 0;
}
'''

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe',type=Path,required=True);parser.add_argument('--generated',type=Path,default=ROOT/'generated')
    parser.add_argument('--sanitize',action='store_true');parser.add_argument('--report',type=Path)
    args=parser.parse_args();manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
    if hashlib.sha256(args.exe.read_bytes()).hexdigest()!=manifest['original_sha256']:raise ValueError('Unsupported OEM executable')
    spec=importlib.util.spec_from_file_location('renderer',ROOT/'scripts/integrate_native_render.py');renderer=importlib.util.module_from_spec(spec);spec.loader.exec_module(renderer)
    found={};helper=None
    for path in args.generated.glob('recomp_*.c'):
        for match in oracle.PATTERN.finditer(path.read_text()):
            entry=int(match[1],16)
            if entry==0x4a9f00:helper=match[0]
            if entry not in ENTRIES:continue
            body=match[0].replace(renderer.hook(entry),'')
            body=body.replace(f'    gp_native_session_require_frame(0x{entry:08X}u);\n','').replace(f'    gp_native_engine_require_primitive(0x{entry:08X}u);\n','')
            if hashlib.sha256(body.encode()).hexdigest()!=manifest['primitive_entry_source_sha256'][f'0x{entry:08X}']:raise ValueError(f'Changed original {entry:08X}')
            if entry in found:raise ValueError('Duplicate original entry')
            found[entry]=body
    if set(found)!=set(ENTRIES) or not helper:raise ValueError('Missing original polygon/helper')
    # The source helper is also checked against its pinned original x87 body.
    if hashlib.sha256(helper.encode()).hexdigest()!='724e778018cbbd5ba4011f69f84aa60366f4df08094909bbc4482f469050158c':raise ValueError('Changed original truncation helper')
    with tempfile.TemporaryDirectory(prefix='gp-polygon-oracle-') as directory:
        d=Path(directory);source=d/'oracle.c';binary=d/'oracle';data=d/'image.bin'
        source.write_text(PREFIX+helper+'\n'.join(found[e] for e in ENTRIES)+MAIN)
        data.write_bytes(pefile.PE(str(args.exe)).get_memory_mapped_image())
        native=d/'native.o'
        sanitize=['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if args.sanitize else []
        subprocess.run(['cc','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-std=c11','-Wall','-Wextra','-Werror','-O1','-UNDEBUG','-I'+str(ROOT/'src/render'),
            '-c',str(ROOT/'src/render/engine_polygon_variants.c'),'-o',str(native)]+sanitize,check=True)
        subprocess.run(['cc','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
            '-I'+str(ROOT/'src/render'),'-I'+str(args.generated),'-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(source),str(native),
            str(ROOT/'tests/native_live_material_stubs.c'),str(ROOT/'src/render/engine_material_state.c'),
            '-lm','-o',str(binary)]
            +sanitize+(['-fno-sanitize=alignment'] if args.sanitize else []),check=True)
        run=subprocess.run([str(binary),str(data)],capture_output=True,text=True);print(run.stdout,end='');print(run.stderr,end='');run.check_returncode()
    if args.report:args.report.write_text(json.dumps({'original_sha256':manifest['original_sha256'],'entries':{f'0x{e:08X}':manifest['primitive_entry_source_sha256'][f'0x{e:08X}'] for e in ENTRIES},'cases':24576,'passed':True,'sanitized':args.sanitize,'sanitizer_boundary':'Native module fully ASan/UBSan; original x86 oracle excludes alignment checks for packed source records.' if args.sanitize else None,'scope':'Original prepared data and ABI comparison; native normalized depth explicitly compared as mapping. No game or original hardware rasterization acceptance.'},indent=2)+'\n')

if __name__=='__main__':main()
