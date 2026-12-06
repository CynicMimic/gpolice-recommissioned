#!/usr/bin/env python3
"""Original 49F330 geometry and ordered material differential."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import pefile
import native_render_line_original as oracle

ROOT=Path(__file__).resolve().parents[1]
PREFIX=oracle.PREFIX.replace('#include "engine_line_variants.h"',
    '#include "engine_general_polygon.h"')
PREFIX += r'''
void sub_0047F888(void){esp+=4;}
void sub_0047F8B8(void){abort();}
static uint32_t bits(float value){uint32_t raw;memcpy(&raw,&value,4);return raw;}
static float real(uint32_t address){float value;memcpy(&value,hle_ptr(address),4);return value;}
'''
MAIN=r'''
static uint32_t seed=0x49f330;
static uint32_t next(void){seed=seed*1664525u+1013904223u;return seed;}
int main(int argc,char **argv){
    assert(argc==2);void *arena=calloc(1,0x800000);assert(arena);
    g_mem_base=(ptrdiff_t)(uintptr_t)arena;
    FILE *f=fopen(argv[1],"rb");assert(f);
    assert(fread(hle_ptr(0x400000),1,0x400000,f)>0);assert(!ferror(f));fclose(f);
    gp_engine_view view={reader,NULL,0,640,480,0,0,0,1,1000};
    for(unsigned trial=0;trial<1024;trial++){
        uint32_t count=trial%32u==0u?0u:
            trial%32u==1u?1u:trial%8u==0u?2u:3u+trial%6u;
        uint32_t mode=trial%16u==0u?0u:1u;
        int textured=trial&1;
        uint32_t flags=trial%32u;
        if((flags&3u)==3u)flags&=~3u;
        uint32_t cache_word=0xa5b50000u|((trial*37u)&0x30fu);
        uint32_t initial_token=(trial%3u)==0u?(textured?73u:0u):91u;
        uint32_t key_flag=textured&&((trial/4u)&1u);
        uint32_t key_option=(trial/8u)&1u;
        uint32_t filter_option=(trial/16u)&1u;
        MEM32(0x600000)=count;MEM32(0x600004)=flags;
        MEM32(0x57978c)=mode;MEM32(0x5429d0)=640;MEM32(0x5429d4)=480;
        MEM32(0x600008)=textured?0x600500:0;
        MEM32(0x600010)=0x600100;
        if(textured){
            MEM32(0x600500)=0x600600;MEM16(0x6005fa)=1;
            MEM16(0x600604)=1;MEM8(0x600606)=key_flag;
            uint32_t reg=0x5429e0+72,slot=0x5694d0+24;
            MEM32(reg+0x44)=1;MEM32(reg+0x1c)=bits(128.f);
            MEM32(reg+0x20)=bits(128.f);MEM32(reg+0x24)=bits(64.f);
            MEM32(reg+0x28)=bits(32.f);MEM32(slot+8)=73;
            MEM32(slot+16)=bits(256.f);MEM32(slot+20)=bits(256.f);
        }
        for(unsigned i=0;i<count;i++){
            uint32_t at=0x601000+32*i;MEM32(0x600100+4*i)=at;
            float x=(float)((int)(next()%1000)-200);
            float y=(float)((int)(next()%800)-150);
            MEM32(at)=bits(x);MEM32(at+4)=bits(y);
            MEM32(at+8)=bits((float)(1+(next()%1000))/1000.f);
            MEM32(at+12)=bits(1.f);MEM32(at+16)=next();MEM32(at+20)=next();
            MEM32(at+24)=bits((float)(next()%1000)/1000.f);
            MEM32(at+28)=bits((float)(next()%1000)/1000.f);
        }
        gp_engine_general_polygon decoded;char error[256];
        assert(gp_engine_decode_general_polygon_49f330(&view,0x600000,
            textured,textured?0.5f:1.f,textured?0.5f:1.f,
            textured?0.25f:0.f,textured?0.125f:0.f,
            &decoded,error,sizeof error));
        gp_engine_material_state state={0};state.alpha_state_id=27;
        gp_engine_polygon_cache cache={cache_word,initial_token};
        gp_engine_general_material_input material={flags,textured?73u:0u,
            key_flag,key_option,filter_option,27};
        gp_engine_general_material_events expected;
        assert(gp_engine_general_material_49f330(&state,&cache,&material,&expected));
        MEM32(0x588afc)=640;MEM32(0x588b00)=480;
        MEM32(0x579678)=0x650000;MEM32(0x57967c)=0x655000;
        MEM32(0x57968c)=0x660000;MEM32(0x579690)=0x665000;
        MEM32(0x579684)=0;MEM32(0x579688)=0;
        MEM32(0x57963c)=cache_word;MEM32(0x579640)=initial_token;MEM32(0x5429c8)=27;
        MEM32(0x57960c)=filter_option;MEM32(0x5796a0)=key_option;g_fp_top=0;
        eax=0x600000;esi=0x1234;edi=0x5678;ebp=0x9abc;
        esp=0x700000;MEM32(esp)=RECOMP_RETADDR;
        sub_0049F330();
        if(esp!=0x700004||MEM32(0x579684)!=decoded.face.vertex_count){
            fprintf(stderr,"trial%u textured%d count%u esp%08x original-count%u\n",
                trial,textured,count,esp,MEM32(0x579684));abort();
        }
        if(MEM32(0x57963c)!=cache.current_state_word||
           MEM32(0x579640)!=cache.current_device_texture_token||
           MEM16(0x660002)!=expected.event_count){
            fprintf(stderr,"material trial%u flags%x cache %08x/%08x token %u/%u events %u/%u\n",
                trial,flags,MEM32(0x57963c),cache.current_state_word,
                MEM32(0x579640),cache.current_device_texture_token,
                MEM16(0x660002),expected.event_count);abort();
        }
        for(unsigned e=0;e<expected.event_count;e++){
            if(MEM32(0x660004+8*e)!=expected.events[e].id||
               MEM32(0x660008+8*e)!=expected.events[e].value){
                fprintf(stderr,"material event trial%u flags%x event%u original %u=%u decoded %u=%u\n",
                    trial,flags,e,MEM32(0x660004+8*e),MEM32(0x660008+8*e),
                    expected.events[e].id,expected.events[e].value);abort();
            }
        }
        for(unsigned i=0;i<decoded.face.vertex_count;i++){
            gp_render_vertex *v=&decoded.face.vertices[i];uint32_t at=0x650000+i*32;
            if(real(at)!=v->x||real(at+4)!=v->y||real(at+8)!=v->depth||
               real(at+12)!=v->reciprocal_w||
               ((textured||i>=count)&&(real(at+24)!=v->u||real(at+28)!=v->v))){
                fprintf(stderr,"trial%u vertex%u source %g %g %g %g %g %g decoded %g %g %g %g %g %g\n",
                    trial,i,real(at),real(at+4),real(at+8),real(at+12),real(at+24),real(at+28),
                    v->x,v->y,v->depth,v->reciprocal_w,v->u,v->v);abort();
            }
            uint32_t rgba=(uint32_t)v->rgba[3]<<24|(uint32_t)v->rgba[0]<<16|
                (uint32_t)v->rgba[1]<<8|v->rgba[2];
            assert(MEM32(at+16)==rgba);
        }
    }
    puts("Original 49F330 geometry/material count0-8: 1024 cases passed");
    free(arena);return 0;
}
'''
def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--exe',type=Path,required=True);ap.add_argument('--sanitize',action='store_true')
    args=ap.parse_args();manifest=json.loads((ROOT/'src/render/oem-seams.json').read_text())
    if hashlib.sha256(args.exe.read_bytes()).hexdigest()!=manifest['original_sha256']:
        raise ValueError('Changed original OEM executable')
    source=(ROOT/'generated/recomp_0100.c').read_text()
    match=re.search(r'void sub_0049F330\(void\) \{.*?\n\}',source,re.S)
    if not match:raise ValueError('Missing original 49F330 body')
    body=match.group(0).replace('    gp_native_session_require_frame(0x0049F330u);\n','').replace(
        '    gp_native_engine_require_primitive(0x0049F330u);\n','').replace(
        '    if (gp_native_general_polygon_entry(eax)) { esp += 4; RECOMP_RETURN(); }\n','')
    if hashlib.sha256(body.encode()).hexdigest()!=manifest['primitive_entry_source_sha256']['0x0049F330']:
        raise ValueError('Changed original 49F330 body')
    with tempfile.TemporaryDirectory(prefix='gp-general-polygon-oracle-') as tmp:
        d=Path(tmp);c=d/'oracle.c';binary=d/'oracle';image=d/'image.bin'
        c.write_text(PREFIX+body+MAIN)
        image.write_bytes(pefile.PE(str(args.exe)).get_memory_mapped_image())
        flags=['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if args.sanitize else []
        cmd=['cc','-std=gnu11','-O1','-UNDEBUG','-DRECOMP_X87_EXTENDED=1',
            '-DRECOMP_STRICT_DISPATCH=1','-I'+str(ROOT/'src/render'),
            '-I'+str(ROOT/'generated'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/win32hle'),
            '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(c),
            str(ROOT/'src/render/engine_general_polygon.c'),
            str(ROOT/'src/render/engine_material_state.c'),'-lm','-o',str(binary),*flags]
        if args.sanitize:cmd+=['-fno-sanitize=alignment']
        subprocess.run(cmd,check=True)
        result=subprocess.run([str(binary),str(image)],capture_output=True,text=True,
            env=os.environ|{'ASAN_OPTIONS':'detect_leaks=0:halt_on_error=1:abort_on_error=1',
                            'UBSAN_OPTIONS':'halt_on_error=1:print_stacktrace=1'})
        print(result.stdout,end='');print(result.stderr,end='');result.check_returncode()
if __name__=='__main__':main()
