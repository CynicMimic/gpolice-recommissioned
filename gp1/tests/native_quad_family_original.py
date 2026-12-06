#!/usr/bin/env python3
"""Compare direct 49C2D4 quad output with the hash-pinned OEM function."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import pefile
import native_render_line_original as oracle
import native_tinted_sprite_original as tinted

ROOT=Path(__file__).resolve().parents[1]
PREFIX=tinted.PREFIX.replace('#include "engine_tinted_sprite.h"','#include "engine_quad_family.h"')
MAIN=r'''
static uint32_t rng=0x49c2d4;
static unsigned next(void){rng=rng*1664525u+1013904223u;return rng;}
int main(int argc,char **argv){
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);fclose(f);
    char error[256];unsigned compared=0;
    for(unsigned flags=0;flags<256;++flags)for(unsigned opacity=0;opacity<2;++opacity)
    for(unsigned keyed=0;keyed<2;++keyed)for(unsigned trial=0;trial<4;++trial){
        unsigned tw=32+next()%128,th=16+next()%128;
        gp_engine_direct_quad input={0};input.source_x=next()%tw;input.source_y=next()%th;
        input.width=1+next()%(tw-input.source_x);input.height=1+next()%(th-input.source_y);
        input.x=(int)(next()%320)-160;input.y=(int)(next()%240)-120;
        uint32_t raw_alpha=trial==0?0:trial==1?128:trial==2?255:
            (flags&1u)?0x100u:(uint8_t)next();
        input.alpha=(uint8_t)raw_alpha;
        gp_engine_rect viewport={(int)(next()%120)-60,(int)(next()%100)-50,80,60};
        gp_engine_quad_result decoded;assert(gp_engine_decode_direct_quad(&input,&viewport,tw,th,flags,opacity,keyed,&decoded,error,sizeof error));
        decoded.blend_enabled=(opacity&&raw_alpha!=255)||((flags&1u)&&keyed);
        MEM32(0x53e0b8)=0x601000;MEM32(0x60100c)=0x602000;
        MEM32(0x602008)=viewport.x;MEM32(0x60200c)=viewport.y;
        unsigned tagged=trial&1;MEM32(0x600000)=0x610000|tagged;
        MEM16(0x610000)=tw;MEM16(0x610002)=th;MEM16(0x610004)=0;MEM8(0x610006)=flags;
        MEM16(0x60fffa)=0;pins=unpins=0;
        unsigned ax=next()%64,ay=next()%64,aw=256,ah=256;
        memset(hle_ptr(0x5429e0),0,72);real_float(0x5429e0+36,ax);real_float(0x5429e0+40,ay);
        real_float(0x5694d0+16,aw);real_float(0x5694d0+20,ah);
        MEM32(0x579604)=opacity;MEM32(0x5796a0)=keyed;MEM32(0x5429c8)=27;
        MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
        MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
        MEM32(0x579684)=0;MEM32(0x579688)=0;MEM32(0x579640)=0;MEM8(0x57963c)=0;g_fp_top=0;
        eax=0x600000;edx=input.source_x;ebx=input.source_y;ecx=input.width;
        esi=0x1234;edi=0x5678;ebp=0x9abc;esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
        MEM32(esp+4)=input.height;MEM32(esp+8)=input.x;MEM32(esp+12)=input.y;MEM32(esp+16)=raw_alpha;
        sub_0049C2D4();
        assert(esp==0x700014&&esi==0x1234&&edi==0x5678&&ebp==0x9abc&&!MEM16(0x60fffa));
        assert(MEM32(0x579684)==4&&g_fp_top==0);
        assert(pins==tagged&&unpins==1);
        assert(!!(MEM8(0x57963c)&8)==decoded.blend_enabled);
        assert(!!(MEM8(0x57963c)&4)==decoded.color_key);
        for(size_t i=0;i<4;i++){
            uint32_t a=0x650000+(uint32_t)i*32;gp_render_vertex *v=&decoded.face.vertices[i];
            assert(read_float(a)==v->x&&read_float(a+4)==v->y);
            assert(read_float(a+8)==v->depth&&read_float(a+12)==v->reciprocal_w);
            assert(fabsf((read_float(a+24)*aw-ax)/tw-v->u)<1e-6f);
            assert(fabsf((read_float(a+28)*ah-ay)/th-v->v)<1e-6f);
            assert(MEM32(a+16)==((uint32_t)v->rgba[3]<<24|0xffffffu));
        }
        ++compared;
    }
    printf("PASS49C2D4: %u original quad/UV/alpha/key/ABI cases\n",compared);free(arena);
}
'''
def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--exe',type=Path,required=True);ap.add_argument('--sanitize',action='store_true')
    ap.add_argument('--report',type=Path);a=ap.parse_args()
    manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
    if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=manifest['original_sha256']:raise ValueError('Changed original OEM')
    found=[]
    for path in (ROOT/'generated').glob('recomp_*.c'):
        for match in oracle.PATTERN.finditer(path.read_text()):
            if int(match[1],16)!=0x49c2d4:continue
            original=match[0].replace('    gp_native_session_require_frame(0x0049C2D4u);\n','').replace('    gp_native_engine_require_primitive(0x0049C2D4u);\n','').replace('    if (gp_native_direct_quad_entry(eax, edx, ebx, ecx, esp)) { esp += 20; RECOMP_RETURN(); }\n','')
            if hashlib.sha256(original.encode()).hexdigest()!=manifest['primitive_entry_source_sha256']['0x0049C2D4']:raise ValueError('Changed original 49C2D4 body')
            found.append(original)
    if len(found)!=1:raise ValueError('Missing or repeated original 49C2D4')
    with tempfile.TemporaryDirectory(prefix='gp-quad-original-') as directory:
        d=Path(directory);source=d/'oracle.c';binary=d/'oracle';data=d/'image.bin'
        source.write_text(PREFIX+found[0]+MAIN);data.write_bytes(pefile.PE(str(a.exe)).get_memory_mapped_image())
        command=['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
            '-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),'-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(source),str(ROOT/'src/render/engine_quad_family.c'),'-lm','-o',str(binary)]
        if a.sanitize:command+=['-fsanitize=address,undefined','-fno-omit-frame-pointer']
        subprocess.run(command,check=True)
        subprocess.run([str(binary),str(data)],check=True)
    if a.report:a.report.write_text(json.dumps({'entry':'0x0049C2D4','cases':4096,'original_sha256':manifest['original_sha256'],'result':'passed','scope':'Pinned original quad oracle, not GPU/game acceptance'},indent=2)+'\n')
if __name__=='__main__':main()
