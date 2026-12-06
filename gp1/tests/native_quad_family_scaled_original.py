#!/usr/bin/env python3
"""Compare scaled 49D0B4/49DA44 quads with hash-pinned original bodies."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import pefile
import native_render_line_original as oracle
import native_tinted_sprite_original as tinted

ROOT=Path(__file__).resolve().parents[1]
PREFIX=tinted.PREFIX.replace('#include "engine_tinted_sprite.h"','#include "engine_quad_family.h"')
MAIN=r'''
static uint32_t rng=0x49d0b4;
static unsigned next(void){rng=rng*1664525u+1013904223u;return rng;}
int main(int argc,char **argv){
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);fclose(f);
    char error[256];unsigned compared=0,bottom=0,right_and_bottom=0;
    for(unsigned texture_flags=0;texture_flags<4;++texture_flags)
    for(unsigned flags_index=0;flags_index<64;++flags_index)for(unsigned trial=0;trial<24;++trial){
        unsigned flags=(flags_index&31u)|((flags_index&32u)?256u:0u);
        unsigned tw=64,th=64;gp_engine_scaled_quad input={0};
        input.source_x=2+next()%5;input.source_y=3+next()%5;
        input.source_width=15+next()%10;input.source_height=12+next()%10;
        input.x=(int)(next()%120)-20;input.y=(int)(next()%100)-20;
        input.width=20+next()%25;input.height=18+next()%20;
        if(trial==0){input.x=2;input.y=2;input.source_height=0;input.height=0;}
        if(input.y+input.height>60){++bottom;if(input.x+input.width>80)++right_and_bottom;}
        input.orientation=flags;input.top_rgb=0x128ad4;input.bottom_rgb=0xe43791;
        gp_engine_rect viewport={5,7,80,60};gp_engine_quad_result decoded;
        /* Out-of-image source coordinates are emitted by the OEM too. Trial
         * 16 replays the user's fatal tuple, including flags and viewport. */
        if(trial==16){tw=th=128;input.source_x=0;input.source_y=-4;
            input.source_width=127;input.source_height=131;input.x=490;input.y=533;
            input.width=639;input.height=550;input.orientation=0x63;
            viewport=(gp_engine_rect){0,0,3199,1999};}
        if(trial>=17){
            input.source_x=(trial&1)?-4:60;input.source_y=(trial&2)?-7:62;
            input.source_width=127;input.source_height=131;
        }
        if(!gp_engine_decode_scaled_quad(ENTRY,&input,&viewport,tw,th,texture_flags,1,1,&decoded,error,sizeof error))
            {fprintf(stderr,"decoder reject entry%x tex%x flags%x trial%u dest%d,%d %d,%d: %s\n",ENTRY,texture_flags,flags,trial,input.x,input.y,input.width,input.height,error);return 5;}
        MEM32(0x53e0b8)=0x601000;MEM32(0x60100c)=0x602000;
        MEM32(0x602008)=viewport.x;MEM32(0x60200c)=viewport.y;
        MEM32(0x602018)=viewport.width;MEM32(0x60201c)=viewport.height;
        unsigned tagged=trial&1;MEM32(0x600000)=0x610000|tagged;
        MEM16(0x610000)=tw;MEM16(0x610002)=th;MEM16(0x610004)=0;MEM8(0x610006)=texture_flags;
        MEM16(0x60fffa)=0;pins=unpins=0;
        unsigned ax=tw,ay=th,aw=256,ah=256;
        memset(hle_ptr(0x5429e0),0,72);real_float(0x5429e0+28,tw);real_float(0x5429e0+32,th);
        real_float(0x5429e0+60,(float)tw/aw);real_float(0x5429e0+64,(float)th/ah);
        real_float(0x5694d0+16,aw);real_float(0x5694d0+20,ah);
        MEM32(0x579604)=1;MEM32(0x5796a0)=1;MEM32(0x5429c8)=27;
        MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
        MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
        MEM32(0x579684)=0;MEM32(0x579688)=0;MEM32(0x579640)=0;MEM8(0x57963c)=0;g_fp_top=0;
        eax=0x600000;edx=input.source_x;ebx=input.source_y;ecx=input.source_width;
        esi=0x1234;edi=0x5678;ebp=0x9abc;esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
        MEM32(esp+4)=input.source_height;MEM32(esp+8)=input.x;MEM32(esp+12)=input.y;
        MEM32(esp+16)=input.width;MEM32(esp+20)=input.height;MEM32(esp+24)=input.orientation;
        if(ENTRY==0x49da44){MEM32(esp+28)=0xdeadbeef;MEM32(esp+32)=input.top_rgb;MEM32(esp+36)=input.bottom_rgb;}
        CALL_ORIGINAL();
        if(esp!=(ENTRY==0x49da44?0x700028:0x70001c)||esi!=0x1234||edi!=0x5678||ebp!=0x9abc||MEM16(0x60fffa))
            {fprintf(stderr,"ABI entry%x trial%u flags%x\n",ENTRY,trial,flags);return 2;}
        unsigned count=(unsigned)decoded.face.vertex_count;
        if(MEM32(0x579684)!=count){fprintf(stderr,"count entry%x trial%u flags%x expected%u got%u\n",ENTRY,trial,flags,count,MEM32(0x579684));return 3;}
        for(unsigned i=0;i<count;i++){
            uint32_t a=0x650000+i*32;gp_render_vertex *v=&decoded.face.vertices[i];
            float x=read_float(a),y=read_float(a+4),u=(read_float(a+24)*aw-ax)/tw,vv=(read_float(a+28)*ah-ay)/th;
            uint32_t rgba=((uint32_t)v->rgba[3]<<24)|((uint32_t)v->rgba[0]<<16)|((uint32_t)v->rgba[1]<<8)|v->rgba[2];
            if(x!=v->x||y!=v->y||fabsf(u-v->u)>1e-5f||fabsf(vv-v->v)>1e-5f||MEM32(a+16)!=rgba){
                fprintf(stderr,"source %d,%d %d,%d destination %d,%d %d,%d\n",input.source_x,input.source_y,input.source_width,input.source_height,input.x,input.y,input.width,input.height);
                fprintf(stderr,"vertex entry%x trial%u tex%x flags%x i%u XY expected%.2f,%.2f got%.2f,%.2f UV expected%.4f,%.4f got%.4f,%.4f RGB expected%08x got%08x\n",
                    ENTRY,trial,texture_flags,flags,i,v->x,v->y,x,y,v->u,v->v,u,vv,rgba,MEM32(a+16));return 4;}
        }
        ++compared;
    }
    assert(bottom&&right_and_bottom);
    printf("PASS scaled entry%x: %u original geometry/UV/colour/ABI cases (%u bottom clipped, %u right+bottom)\n",ENTRY,compared,bottom,right_and_bottom);free(arena);
}
'''
def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--entry',choices=['49d0b4','49da44'],required=True)
    ap.add_argument('--sanitize',action='store_true');ap.add_argument('--report',type=Path);a=ap.parse_args()
    entry=int(a.entry,16);manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
    if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=manifest['original_sha256']:raise ValueError('Changed original OEM')
    found=[]
    for path in (ROOT/'generated').glob('recomp_*.c'):
        for match in oracle.PATTERN.finditer(path.read_text()):
            if int(match[1],16)!=entry:continue
            original=match[0].replace(f'    gp_native_session_require_frame(0x{entry:08X}u);\n','').replace(f'    gp_native_engine_require_primitive(0x{entry:08X}u);\n','')
            original=original.replace(f'    if (gp_native_scaled_entry(0x{entry:08X}u, eax, edx, ebx, ecx, esp)) {{ esp += {40 if entry==0x49da44 else 28}; RECOMP_RETURN(); }}\n','')
            if hashlib.sha256(original.encode()).hexdigest()!=manifest['primitive_entry_source_sha256'][f'0x{entry:08X}']:raise ValueError('Changed original scaled quad body')
            found.append(original)
    if len(found)!=1:raise ValueError('Missing or repeated original scaled quad')
    with tempfile.TemporaryDirectory(prefix='gp-scaled-quad-original-') as directory:
        d=Path(directory);source=d/'oracle.c';binary=d/'oracle';data=d/'image.bin'
        call=f'sub_00{a.entry.upper()}'
        source.write_text(PREFIX+found[0]+MAIN.replace('ENTRY',f'0x{entry:x}').replace('CALL_ORIGINAL',call))
        data.write_bytes(pefile.PE(str(a.exe)).get_memory_mapped_image())
        command=['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1',
            '-I'+str(ROOT/'src/render'),'-I'+str(ROOT/'generated'),'-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(source),str(ROOT/'src/render/engine_quad_family.c'),
            str(ROOT/'src/render/engine_sprite.c'),'-lm','-o',str(binary)]
        if a.sanitize:command+=['-fsanitize=address,undefined','-fno-sanitize=shift','-fno-omit-frame-pointer']
        environment=os.environ.copy()
        if a.sanitize:environment.update(ASAN_OPTIONS='detect_leaks=0:abort_on_error=1',UBSAN_OPTIONS='halt_on_error=1')
        subprocess.run(command,check=True);subprocess.run([str(binary),str(data)],check=True,env=environment)
    if a.report:a.report.write_text(json.dumps({'entry':f'0x{entry:08X}','original_sha256':manifest['original_sha256'],'result':'passed','scope':'Pinned original scaled quad oracle only'},indent=2)+'\n')
if __name__=='__main__':main()
