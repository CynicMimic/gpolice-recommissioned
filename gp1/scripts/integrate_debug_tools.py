#!/usr/bin/env python3
"""Checked native developer menus at the OEM frontend and pause boundaries."""
import argparse,hashlib,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
INCLUDE='#include "../src/debug_tools.h"\n'
def hooks():
    front='L_0042B511:\n    eax = MEM32(eax + 0x8); /* 0x0042B511: mov eax, dword ptr [eax + 8] */'
    reset='L_0042ADC2:\n    SET_LO8(eax, MEM8(0x50506F));'
    action='L_0042B720:\n'
    escape='L_0042B881:\n'
    prepare='L_0042C64B:\n'
    pause='    RECOMP_ENTER(0x00465D70u);\n    RECOMP_REGS_LOCALS'
    start='    RECOMP_CALL(sub_00428218); /* 0x00457D4D: call 0x428218 */'
    return [(front,front.replace('    eax =','    if (gp_debug_tools_frontend()) goto L_0042C492;\n    eax =',1),1),
            (reset,reset.replace('    SET_LO8', '    if (gp_debug_tools_preview()) goto L_0042ADD7;\n    SET_LO8'),1),
            (action,action+'    gp_debug_tools_frontend_action(MEM16(ebp + 0x7E));\n',1),
            (escape,escape+'    gp_debug_tools_frontend_action(~0u);\n',2),
            (prepare,prepare+'    gp_debug_tools_prepare_mission();\n',1),
            (pause,pause+'\n    if (gp_debug_tools_pause()) { esp+=4; RECOMP_RETURN(); }',1),
            (start,start+'\n    gp_debug_tools_mission_start();',36)]
def integrate(directory):
    files={p:p.read_text() for p in sorted(directory.glob('recomp_*.c'))};report=[]
    for old,new,count in hooks():
        cleaned={p:s.replace(new,old) for p,s in files.items()}
        actual=sum(s.count(old) for s in cleaned.values())
        if actual!=count:raise ValueError(f'Debug seam expected {count}, found {actual}: {old}')
        files={p:s.replace(old,new) for p,s in cleaned.items()};report.append({'marker':old,'copies':actual})
    prepared={}
    for p,s in files.items():
        if 'gp_debug_tools_' not in s:continue
        s=s.replace(INCLUDE,'');marker='#include "recomp_types.h"\n'
        if s.count(marker)!=1:raise ValueError('Missing unique register header')
        prepared[p]=s.replace(marker,marker+INCLUDE)
    for p,s in prepared.items():
        if s!=p.read_text():p.write_text(s)
    return report
if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--generated',type=Path,default=ROOT/'generated');a=ap.parse_args()
    if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=SHA:raise ValueError('Unsupported original EXE')
    report=integrate(a.generated)
    (ROOT/'evidence/debug-tools-integration.json').write_text(json.dumps({'original_sha256':SHA,'hooks':report},indent=2)+'\n')
    print('Verified debug menus:',sum(x['copies'] for x in report),'source seams')
