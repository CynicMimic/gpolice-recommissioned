#!/usr/bin/env python3
"""Source-level camera tools for the exact OEM lift; no executable-code writes."""
import argparse
import hashlib
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
INCLUDE='#include "../src/camera_tools.h"\n'
def call(pc,target):return f'    RECOMP_CALL(sub_00{target}); /* 0x00{pc}: call 0x{target.lower()} */'
def hooks():
    rows=[]
    old=call('43F6F3','482318')
    rows.append((old,'    { struct gp_camera_view gp_view=gp_camera_tools_view(eax,edx,ebx);\n'
        '      eax=gp_view.position; edx=gp_view.matrix; ebx=gp_view.velocity; }\n'+old,1))
    old=call('458A85','450400')
    rows.append((old,'    if (!gp_camera_tools_hide_cockpit()) {\n'+old+'\n    } else { RECOMP_FLAGS_OUT(); }',36))
    for pc in ('458B11','458B59','458BA8','458BC8'):
        old=call(pc,'44C7D8')
        rows.append((old,'    if (!gp_camera_tools_hide_hud()) {\n'+old+'\n    } else { RECOMP_FLAGS_OUT(); }',36))
    old=call('458C2A','461B18');rows.append((old,'    gp_camera_tools_end();\n'+old,36))
    old=call('469F62','492610');rows.append((old,old+'\n    gp_camera_tools_end();',6))
    return rows

def integrate(directory):
    files={p:p.read_text() for p in sorted(directory.glob('recomp_*.c'))}
    if not files:raise ValueError('No generated sources')
    # Upgrade the previously installed free-camera-only cockpit guard before
    # applying the same exact-site/count checks. No general source rewriting.
    old,new,_=hooks()[1]
    previous=new.replace('gp_camera_tools_hide_cockpit()','gp_camera_tools_active()')
    files={p:s.replace(previous,old) for p,s in files.items()}
    report=[]
    for old,new,count in hooks():
        cleaned={p:s.replace(new,old) for p,s in files.items()}
        actual=sum(s.count(old) for s in cleaned.values())
        if actual!=count:raise ValueError(f'Camera hook expected {count}, found {actual}: {old}')
        files={p:s.replace(old,new) for p,s in cleaned.items()}
        report.append({'marker':old.strip(),'copies':actual})
    prepared={}
    for p,s in files.items():
        if not ('gp_camera_tools_' in s):continue
        s=s.replace(INCLUDE,'');header='#include "recomp_types.h"\n'
        if s.count(header)!=1:raise ValueError(f'Missing unique register header: {p.name}')
        prepared[p]=s.replace(header,header+INCLUDE)
    for p,s in prepared.items():
        if s!=p.read_text():p.write_text(s)
    return report

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--generated',type=Path,default=ROOT/'generated')
    ap.add_argument('--report',type=Path,default=ROOT/'evidence/camera-tools-integration.json');a=ap.parse_args()
    if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=SHA:raise ValueError('Unsupported OEM executable')
    rows=integrate(a.generated);a.report.write_text(json.dumps({'original_sha256':SHA,'hooks':rows},indent=2)+'\n')
    print('Verified native camera integration:',len(rows),'seams,',sum(r['copies'] for r in rows),'copies')
if __name__=='__main__':main()
