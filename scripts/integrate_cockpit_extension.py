#!/usr/bin/env python3
"""Complete the original cockpit selection and add the marked model-space fills."""
import argparse,hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
INCLUDE='#include "../src/cockpit_extension.h"\n'
HOOK='    gp_cockpit_extension_draw(eax);\n'
def integrate(directory,check=False):
 p=Path(directory)/'recomp_0090.c';old=p.read_text();new=old
 for site,count in [('0048FBBE',7),('0048FBDC',7),('004901C0',5)]:
  call=f'    RECOMP_CALL(sub_00487988); /* 0x{site}: call 0x487988 */'
  begin='    gp_native_shadow_live_draw_begin(eax);\n'
  guarded=begin+call
  legacy=begin+HOOK+call
  if new.count(HOOK+guarded)==count:continue
  if new.count(legacy)==count:
   new=new.replace(legacy,HOOK+guarded)
  elif new.count(guarded)==count and HOOK+guarded not in new:
   new=new.replace(guarded,HOOK+guarded)
  else:raise ValueError('Unknown/partial cockpit draw seam: '+site)
 if INCLUDE not in new:
  header='#include "recomp_types.h"\n'
  if new.count(header)!=1:raise ValueError('Unexpected generated header')
  new=new.replace(header,header+INCLUDE,1)
 prepared={p:new}
 p=Path(directory)/'recomp_0047.c';old_selection=p.read_text();new_selection=old_selection
 # The OEM view-direction shortcut selects only the centre during flight;
 # pause bypasses it. Let normal viewport clipping handle the complete interior.
 select='    edx = MEM32(0x53113C); /* 0x0045050D: mov edx, dword ptr [0x53113c] */'
 complete=select.replace('MEM32(0x53113C)','gp_cockpit_extension_enabled() ? 0 : MEM32(0x53113C)')
 # 51449c selects original resource 6507: the lower translucent glass sheet.
 # It leaks pink through the newly exposed joins and is unnecessary under the fills.
 glass='    RECOMP_CALL(sub_0048FF4C); /* 0x00450747: call 0x48ff4c */'
 opaque='    if (!gp_cockpit_extension_enabled()) {\n'+glass+'\n    } else { RECOMP_FLAGS_OUT(); }'
 # 5142cc is original bottom resource 6391, including the centre access panel.
 bottom='    RECOMP_CALL(sub_0048FF4C); /* 0x0045079B: call 0x48ff4c */\n    RECOMP_FLAGS_IN();'
 filled=bottom+'\n    gp_cockpit_extension_finish(MEM32(ebp + (-0x2E)));'
 for original,replacement in ((select,complete),(glass,opaque),(bottom,filled)):
  clean=new_selection.replace(replacement,original)
  if clean.count(original)!=1:raise ValueError('Unknown/partial cockpit selection seam: '+original)
  new_selection=clean.replace(original,replacement)
 if INCLUDE not in new_selection:
  header='#include "recomp_types.h"\n'
  if new_selection.count(header)!=1:raise ValueError('Unexpected cockpit selection header')
  new_selection=new_selection.replace(header,header+INCLUDE,1)
 prepared[p]=new_selection
 changed=new!=old or new_selection!=old_selection
 if not check:
  for path,text in prepared.items():
   if path.read_text()!=text:path.write_text(text)
 return changed
if __name__=='__main__':
 ap=argparse.ArgumentParser();ap.add_argument('--exe',type=Path,required=True);ap.add_argument('--directory',type=Path,default=ROOT/'generated');ap.add_argument('--check',action='store_true');a=ap.parse_args()
 if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=SHA:raise ValueError('Unsupported original executable')
 changed=integrate(a.directory,a.check)
 if a.check and changed:raise SystemExit('Cockpit integration has not been applied')
 print('Verified 19 shape aliases and complete cockpit selection, glass gate and lower-fill order')
