#!/usr/bin/env python3
"""Source-level time-stop gates for the exact OEM lift; no executable-code writes."""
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
    # Leave input polling and Escape/pause processing running. Freeze the two
    # ordinary-flight simulation callbacks and both scheduled-event dispatches.
    for pc in ('46868D','46873C'):
        old=f'    RECOMP_ICALL(MEM32(0x5324A4)); /* 0x00{pc}: call dword ptr [0x5324a4] */'
        rows.append((old,'    if (!gp_camera_tools_timestopped()) {\n'+old+'\n    } else { RECOMP_FLAGS_OUT(); }',1))
    for pc in ('468698','468747'):
        old=call(pc,'47A7DC')
        rows.append((old,'    if (!gp_camera_tools_timestopped()) {\n'+old+'\n    } else { RECOMP_FLAGS_OUT(); }',1))
    # The OEM main loop drains one pause reference every unpaused frame.
    # Preserve the time-stop owner, but let a nested Escape owner drain.
    old=call('45868B','482514')
    rows.append((old,'    if (!gp_camera_tools_timestopped() || MEM32(0x525120)>1) {\n'+old+'\n    } else { RECOMP_FLAGS_OUT(); }',36))
    return rows

def integrate(directory):
    files={p:p.read_text() for p in sorted(directory.glob('recomp_*.c'))}
    if not files:raise ValueError('No generated sources')
    report=[]
    for old,new,count in hooks():
        cleaned={p:s.replace(new,old) for p,s in files.items()}
        actual=sum(s.count(old) for s in cleaned.values())
        if actual!=count:raise ValueError(f'Time-stop hook expected {count}, found {actual}: {old}')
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
    ap.add_argument('--report',type=Path,default=ROOT/'evidence/timestop-integration.json');a=ap.parse_args()
    if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=SHA:raise ValueError('Unsupported OEM executable')
    rows=integrate(a.generated);a.report.write_text(json.dumps({'original_sha256':SHA,'hooks':rows},indent=2)+'\n')
    print('Verified native time-stop integration:',len(rows),'seams,',sum(r['copies'] for r in rows),'copies')
if __name__=='__main__':main()
