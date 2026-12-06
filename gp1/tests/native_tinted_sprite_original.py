#!/usr/bin/env python3
"""Compare49E480 clipping, raw RGBA and blend decisions with its pinned lift."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import pefile
import native_render_line_original as oracle

ROOT=Path(__file__).resolve().parents[1]
PREFIX=oracle.PREFIX.split('void sub_004A0D08')[0]+r'''
#include "engine_tinted_sprite.h"
void sub_004A0D08(void){abort();}void sub_004A08B8(void){abort();}
static unsigned pins,unpins;
void sub_0047F8B8(void){eax=MEM32(eax)&~3u;++MEM16(eax-6);++pins;esp+=4;}
void sub_0047F888(void){--MEM16((MEM32(eax)&~3u)-6);++unpins;esp+=4;}
static void real_float(uint32_t a,float f){memcpy(hle_ptr(a),&f,4);}
static float read_float(uint32_t a){float f;memcpy(&f,hle_ptr(a),4);return f;}
'''
MAIN=r'''
static uint32_t state=0x49e480;
static unsigned next(void){state=state*1664525u+1013904223u;return state;}
int main(int argc,char **argv){
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);assert(!ferror(f));fclose(f);
    char error[256];unsigned compared=0;
    for(unsigned low_flags=0;low_flags<8;++low_flags)for(unsigned opacity=0;opacity<2;++opacity)
    for(unsigned keyed=0;keyed<2;++keyed)for(unsigned prior=0;prior<2;++prior)for(unsigned trial=0;trial<256;++trial){
        /* Exercise every original eight-bit flag combination. This entry observes
         * only bit0; high storage/metadata bits must not alter its behavior. */
        unsigned flags=low_flags|((trial&31u)<<3);
        unsigned tw=32+next()%128,th=16+next()%128;
        gp_engine_sprite input={0};input.source_x=next()%tw;input.source_y=next()%th;
        input.source_width=1+next()%(tw-input.source_x);input.source_height=1+next()%(th-input.source_y);
        input.x=(int)(next()%180)-60;input.y=(int)(next()%140)-40;
        for(unsigned c=0;c<4;++c)input.rgba[c]=(uint8_t)next();
        if(trial%4==0)input.rgba[3]=255;if(trial%4==1)input.rgba[3]=128;if(trial%4==2)input.rgba[3]=0;
        uint32_t raw[4]={input.rgba[0],input.rgba[1],input.rgba[2],input.rgba[3]};
        /* OEM shifts and ORs full dwords. Exercise spill between adjacent
         * channels and a full-word alpha distinct from its packed byte. */
        if(trial==40){raw[0]=0x1f0;raw[1]=0x200;raw[2]=0x300;}
        if(trial==41){raw[0]=0x10000;raw[1]=0x100;raw[2]=0x100;raw[3]=0x100;}
        uint32_t packed=(raw[3]<<24)|(raw[0]<<16)|(raw[1]<<8)|raw[2];
        input.rgba[0]=(uint8_t)(packed>>16);input.rgba[1]=(uint8_t)(packed>>8);
        input.rgba[2]=(uint8_t)packed;input.rgba[3]=(uint8_t)(packed>>24);
        gp_engine_rect viewport={(int)(next()%100)-50,(int)(next()%100)-50,80,60};
        if(trial>=248){const int xy[8][2]={{0,0},{-4,-8},{79,59},{80,60},{-999,-999},{-2,0},{0,-3},{999,999}};
            tw=32;th=64;input.source_x=0;input.source_y=0;input.source_width=31;input.source_height=63;
            input.x=xy[trial-248][0];input.y=xy[trial-248][1];}
        gp_engine_tinted_sprite decoded;assert(gp_engine_decode_tinted_sprite(&input,&viewport,tw,th,flags,opacity,keyed,&decoded,error,sizeof error));
        decoded.blend_enabled=(opacity&&raw[3]!=255)||((flags&1u)&&keyed);
        MEM32(0x53e0b8)=0x601000;MEM32(0x60100c)=0x602000;
        MEM32(0x602008)=viewport.x;MEM32(0x60200c)=viewport.y;MEM32(0x602018)=viewport.width;MEM32(0x60201c)=viewport.height;
        unsigned tagged=trial&1;MEM32(0x600000)=0x610000|tagged;MEM16(0x610000)=tw;MEM16(0x610002)=th;
        MEM16(0x610004)=0;MEM8(0x610006)=flags;MEM16(0x60fffa)=0;pins=unpins=0;
        unsigned ax=next()%64,ay=next()%64,aw=256,ah=256;
        memset(hle_ptr(0x5429e0),0,72);real_float(0x5429e0+36,ax);real_float(0x5429e0+40,ay);
        real_float(0x5694d0+16,aw);real_float(0x5694d0+20,ah);
        MEM32(0x579604)=opacity;MEM32(0x5796a0)=keyed;MEM32(0x5429c8)=27;
        MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
        MEM32(0x579684)=0;MEM32(0x579688)=0;MEM32(0x579640)=0;MEM8(0x57963c)=prior?8:0;g_fp_top=0;
        eax=0x600000;edx=input.source_x;ebx=input.source_y;ecx=input.source_width;
        esi=0x1234;edi=0x5678;ebp=0x9abc;esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
        MEM32(esp+4)=input.source_height;MEM32(esp+8)=input.x;MEM32(esp+12)=input.y;
        for(unsigned c=0;c<4;++c)MEM32(esp+16+c*4)=raw[c];
        sub_0049E480();
        assert(esp==0x700020&&esi==0x1234&&edi==0x5678&&ebp==0x9abc&&!MEM16(0x60fffa));
        assert(MEM32(0x579684)==decoded.face.vertex_count&&g_fp_top==0);
        if(decoded.face.vertex_count){
            assert(pins==tagged&&unpins==1);assert(!!(MEM8(0x57963c)&8)==decoded.blend_enabled);
            assert(!!(MEM8(0x57963c)&4)==decoded.color_key);
        }else assert(!pins&&!unpins);
        for(size_t i=0;i<decoded.face.vertex_count;i++){
            uint32_t a=0x650000+(uint32_t)i*32;gp_render_vertex *v=&decoded.face.vertices[i];
            assert(read_float(a)==v->x&&read_float(a+4)==v->y&&read_float(a+8)==v->depth&&read_float(a+12)==v->reciprocal_w);
            assert(fabsf((read_float(a+24)*aw-ax)/tw-v->u)<1e-6f&&fabsf((read_float(a+28)*ah-ay)/th-v->v)<1e-6f);
            assert(MEM32(a+16)==((uint32_t)v->rgba[3]<<24|(uint32_t)v->rgba[0]<<16|(uint32_t)v->rgba[1]<<8|v->rgba[2]));
        }
        ++compared;
    }
    printf("PASS49E480: %u original clip/RGBA/depth/storage/material/atlas/pin/ABI cases\n",compared);free(arena);
}
'''
def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--sanitize',action='store_true');ap.add_argument('--report',type=Path);a=ap.parse_args()
    manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
    if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=manifest['original_sha256']:raise ValueError('Changed original OEM')
    found=[]
    for path in (ROOT/'generated').glob('recomp_*.c'):
        for match in oracle.PATTERN.finditer(path.read_text()):
            if int(match[1],16)!=0x49e480:continue
            original=match[0]
            original=original.replace('    gp_native_session_require_frame(0x0049E480u);\n','').replace('    gp_native_engine_require_primitive(0x0049E480u);\n','')
            original=original.replace('    if (gp_native_tinted_sprite_entry(eax, edx, ebx, ecx, esp)) { esp += 32; RECOMP_RETURN(); }\n','')
            if hashlib.sha256(original.encode()).hexdigest()!=manifest['primitive_entry_source_sha256']['0x0049E480']:raise ValueError('Changed original49E480 body')
            found.append(original)
    if len(found)!=1:raise ValueError('Missing/repeated original49E480')
    with tempfile.TemporaryDirectory(prefix='gp-tinted-original-') as directory:
        d=Path(directory);source=d/'oracle.c';binary=d/'oracle';data=d/'image.bin'
        source.write_text(PREFIX+found[0]+MAIN);data.write_bytes(pefile.PE(str(a.exe)).get_memory_mapped_image())
        command=['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
            '-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),'-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(source),str(ROOT/'src/render/engine_tinted_sprite.c'),'-lm','-o',str(binary)]
        if a.sanitize:command+=['-fsanitize=address,undefined','-fno-omit-frame-pointer']
        subprocess.run(command,check=True);subprocess.run([str(binary),str(data)],check=True)
    if a.report:a.report.write_text(json.dumps({'original_sha256':manifest['original_sha256'],'entry':'0x0049E480','cases':16384,'texture_flags':'all 256 original byte combinations','result':'passed','scope':'Exact original geometry/state oracle; no game or GPU acceptance.'},indent=2)+'\n')
if __name__=='__main__':main()
