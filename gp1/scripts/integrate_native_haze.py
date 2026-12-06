#!/usr/bin/env python3
"""Guarded source integration: snapshot resolved scene before world draw;
scope the original horizon pixels and retain far-spanning world faces."""
import argparse,hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
HEADER='#include "../src/render/native_haze.h"\n'
CALL='    RECOMP_CALL(sub_00451430); /* 0x00458BF0: call 0x451430 */\n    RECOMP_FLAGS_IN();\n'
SITES=[('recomp_0072.c','L_004719AF:\n','L_004719AF:\n    gp_native_haze_prepare(1);\n',1),
 ('recomp_0050.c',CALL,'    gp_render_haze_legacy_overlay(1);\n'+CALL+'    gp_render_haze_legacy_overlay(0);\n',36)]
for filename,pc,label,depth,far,args,count in [
 ('recomp_0086.c','004881D8','0048829D','eax','edx','MEM32(0x53E02C)+4,2,0',4),
 ('recomp_0086.c','00488584','0048864B','eax','ebx','MEM32(0x53E02C)+4,2,0',7),
 ('recomp_0086.c','0048898A','00489111','edx','ecx','ebp-0x7A,MEM16(0x53E04A),0',15),
 ('recomp_0087.c','0048898A','00489111','edx','ecx','ebp-0x7A,MEM16(0x53E04A),0',4),
 ('recomp_0087.c','004893EC','00489420','edx','esi','MEM32(0x53E000)+2+MEM16(0x53E04A)*2,MEM16(0x53E04A),MEM32(0x53E020)',5)]:
 old=f'    if (CMP_GE(_flag_a, _flag_b)) goto L_{label}; /* 0x{pc}: jge 0x{int(label,16):x} */'
 new=f'    if (CMP_GE(_flag_a, _flag_b)) {{ /* 0x{pc}: native haze spanning face */\n      if (!gp_native_haze_keep_polygon({args})) goto L_{label};\n      {depth}={far}-1;\n    }}'
 SITES.append((filename,old,new,count))
# Per-face brightness must not retain a second, camera-depth fade underneath
# the radial per-pixel result. Jump to OEM full visibility, retaining lighting.
for filename,pc,label,count in [
 ('recomp_0086.c','004881E4','00488200',4),
 ('recomp_0086.c','00488590','004885AE',7),
 ('recomp_0086.c','00488996','004889B4',15),
 ('recomp_0087.c','00488996','004889B4',4),
 ('recomp_0087.c','004893F4','00489412',5)]:
 old=f'    if (CMP_LE(_flag_a, _flag_b)) goto L_{label}; /* 0x{pc}: jle 0x{int(label,16):x} */'
 new=old.replace('CMP_LE(_flag_a, _flag_b)','gp_native_distance_active() || CMP_LE(_flag_a, _flag_b)')
 SITES.append((filename,old,new,count))
def integrate(exe,directory,check=False):
 if hashlib.sha256(Path(exe).read_bytes()).hexdigest()!=SHA:raise ValueError('Unsupported original executable')
 changes=[]
 for filename in dict.fromkeys(row[0] for row in SITES):
  path=directory/filename;s=path.read_text();t=s
  # Migrate only the complete former late preparation seam. The new seam
  # precedes dome rendering, which can recursively draw city geometry.
  t=t.replace('L_004719D0:\n    gp_native_haze_prepare(ebx == 2);\n','L_004719D0:\n')
  t=t.replace('    if (!gp_native_haze_replaced()) {\n'+CALL+'    }\n',CALL)
  for name,old,new,count in SITES:
   if name!=filename:continue
   if t.count(new)!=count:
    if t.count(old)!=count:raise ValueError('Unknown haze seam '+filename+': '+old)
    t=t.replace(old,new)
  if filename=='recomp_0072.c' and t.count('gp_native_haze_prepare(')!=1:raise ValueError('Unknown or duplicate haze preparation seam')
  if HEADER not in t:t=t.replace('#include "recomp_types.h"\n','#include "recomp_types.h"\n'+HEADER,1)
  if t!=s:changes.append((path,t))
 if not check:
  for p,t in changes:p.write_text(t)
 return len(changes)
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--exe',required=True);p.add_argument('--directory',type=Path,default=ROOT/'generated');p.add_argument('--check',action='store_true');a=p.parse_args();print(integrate(a.exe,a.directory,a.check))
