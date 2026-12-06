#!/usr/bin/env python3
from pathlib import Path
import subprocess,json
r=Path(__file__).resolve().parents[1]
import argparse, os
parser=argparse.ArgumentParser(description='Enumerate original menu glyph source rectangles without launching the game.')
parser.add_argument('--output',type=Path,required=True)
args=parser.parse_args();p=args.output;p.mkdir(parents=True,exist_ok=True);os.chdir(r);bodies=[]
for f,addr in [(35,'0043AC44'),(22,'00424EF8')]:
 s=(r/f'generated/recomp_{f:04}.c').read_text(); s=s[s.index('L_'+addr+':'):]; s=s[:s.index('\n}')];bodies.append('void f'+addr+'(){uint32_t _cf=0,_flag_a=0,_flag_b=0,_flag_k=FK_NONE;int _df=1;'+s+'}\n')
prefix='''#define RECOMP_GENERATED_CODE
#include "recomp_types.h"
#include <stdio.h>
uint32_t g_eax,g_ecx,g_edx,g_esp,g_ebx,g_esi,g_edi,g_ebp;
ptrdiff_t g_mem_base;
#undef RECOMP_ITAIL
#define RECOMP_ITAIL(x) abort()
#undef RECOMP_CALL
#define RECOMP_CALL(fn) cb(#fn)
#undef RECOMP_FLAGS_IN
#define RECOMP_FLAGS_IN() ((void)0)
#undef RECOMP_FLAGS_OUT
#define RECOMP_FLAGS_OUT() ((void)0)
#undef RECOMP_BACKEDGE
#define RECOMP_BACKEDGE() ((void)0)
static int ch,face;
static void cb(const char *s){if(!strcmp(s,"sub_0048F3C0")){eax=1;return;}
if(strcmp(s,"sub_0046C184"))abort();
printf("%d %d %u %u %u %u %u\\n",face,ch,eax,edx,ebx,ecx,MEM32(esp));esp+=28;}
'''
main='''int main(){g_mem_base=(ptrdiff_t)calloc(1,0x800000);FILE *f=fopen("local/original-v2.gpn","rb");fseek(f,32,SEEK_SET);fread((void *)(g_mem_base+0x400000),1,0x445000,f);fclose(f);for(face=0;face<2;face++)for(ch=33;ch<127;ch++) {eax=0x600000;edx=face?0x600010:100;ebx=100;ecx=255;esp=0x700000;esi=edi=ebp=0;MEM8(eax)=ch;MEM8(eax+1)=0;MEM32(esp+4)=face?0:255;MEM32(esp+8)=255;MEM32(esp+12)=0x600020;MEM32(0x600020)=0;MEM16(0x600010)=100;if(face)f00424EF8();else f0043AC44();}return 0;}'''
(p/'probe.c').write_text(prefix+''.join(bodies)+main)
subprocess.run(['cc','-O0','-Igenerated','-Ithird_party/pcrecomp/runtime/recomp32','-Ithird_party/pcrecomp/runtime/win32hle',str(p/'probe.c'),'-o',str(p/'probe')],check=True)
s=subprocess.check_output([str((p/'probe').resolve())],text=True);rows=[dict(zip(['face','char','atlas','x','y','w','h'],map(int,l.split()))) for l in s.splitlines()];(p/'glyph-rects.json').write_text(json.dumps(rows,indent=2));print(rows[:4],len(rows))
