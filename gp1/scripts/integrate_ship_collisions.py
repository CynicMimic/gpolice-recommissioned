#!/usr/bin/env python3
"""Reproducible, count-checked civilian collision seams in the OEM C lift."""
import argparse
import hashlib
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
INCLUDE='#include "../src/ship_collisions.h"\n'
def hooks():
    old='    edx = MEM32(edx + 0x1A); /* 0x00441FE7: mov edx, dword ptr [edx + 0x1a] */'
    rows=[(old,old.replace('MEM32(edx + 0x1A)','gp_ship_collision_player_mask(ecx,MEM32(edx + 0x1A))'),1)]
    # Only the two player contact tests, not other users of the same mask.
    for pc in ['00442094','004420D3']:
        old=f'    /* test MEM32(edi + 0x1A), 0x0006318Cu */ /* 0x{pc}: test dword ptr [edi + 0x1a], 0x6318c */\n    _flag_a = (uint32_t)(MEM32(edi + 0x1A));'
        rows.append((old,old.replace('(uint32_t)(MEM32(edi + 0x1A))','(uint32_t)(gp_ship_collision_player_mask(ecx,MEM32(edi + 0x1A)))'),1))
    old='    RECOMP_CALL(sub_00415B80); /* 0x00414047: call 0x415b80 */\n    RECOMP_FLAGS_IN();'
    rows.append((old,old+'\n    eax = gp_ship_collision_civilian_damage(ecx, edi, esi, eax);',1))
    marker='L_00458293:\n'
    rows.append((marker,marker+'    gp_ship_collision_mission_begin();\n',36))
    marker='L_00458C2A:\n'
    rows.append((marker,marker+'    gp_ship_collision_attract(0);\n',36))
    return rows

def integrate(directory):
    files={p:p.read_text() for p in directory.glob('recomp_*.c')}
    # Upgrade the earlier unscoped adapter before checking the original markers.
    for p,s in files.items():
        for reg in ('edx','edi'):
            s=s.replace(f'gp_ship_collision_player_mask(MEM32({reg} + 0x1A))',f'MEM32({reg} + 0x1A)')
        files[p]=s
    report=[]
    for old,new,count in hooks():
        cleaned={p:s.replace(new,old) for p,s in files.items()}
        actual=sum(s.count(old) for s in cleaned.values())
        if actual!=count:raise ValueError(f'Collision seam expected {count}, found {actual}: {old}')
        files={p:s.replace(old,new) for p,s in cleaned.items()}
        report.append({'marker':old.splitlines()[0].strip(),'copies':actual})
    for p,s in files.items():
        if 'gp_ship_collision_' not in s:continue
        s=s.replace(INCLUDE,'').replace('#include "recomp_types.h"\n','#include "recomp_types.h"\n'+INCLUDE,1)
        if s!=p.read_text():p.write_text(s)
    return report
if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--generated',type=Path,default=ROOT/'generated')
    ap.add_argument('--report',type=Path,default=ROOT/'evidence/ship-collisions-integration.json');a=ap.parse_args()
    if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=SHA:raise ValueError('Unsupported OEM executable')
    rows=integrate(a.generated)
    a.report.write_text(json.dumps({'original_sha256':SHA,'hooks':rows},indent=2)+'\n')
    print('Verified ship collision integration:',len(rows),'seams')
