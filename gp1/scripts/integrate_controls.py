#!/usr/bin/env python3
"""Guarded, repeatable native control hooks for the verified OEM lift."""
import argparse
import hashlib
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'

def hooks():
    rows = [
        ('    RECOMP_ENTER(0x00468784u);\n    RECOMP_REGS_LOCALS', '    RECOMP_ENTER(0x00468784u);\n    RECOMP_REGS_LOCALS\n    const uint32_t gp_mask_output = eax;',1),
        ('    RECOMP_CALL(sub_004837F4); /* 0x00468D42: call 0x4837f4 */',
         '    RECOMP_CALL(sub_004837F4); /* 0x00468D42: call 0x4837f4 */\n    gp_controls_poll(eax);',1),
        ('    RECOMP_FLAGS_OUT(); esp += 4; RECOMP_RETURN(); /* 0x00468EFB: ret  */',
         '    gp_controls_apply(gp_mask_output);\n    RECOMP_FLAGS_OUT(); esp += 4; RECOMP_RETURN(); /* 0x00468EFB: ret  */',1),
        ('    RECOMP_CALL(sub_004837F4); /* 0x0042CA4D: call 0x4837f4 */',
         '    gp_controls_menu();\n    RECOMP_CALL(sub_004837F4); /* 0x0042CA4D: call 0x4837f4 */',1),
        ('    RECOMP_ENTER(0x0041F648u);\n    RECOMP_REGS_LOCALS',
         '    RECOMP_ENTER(0x0041F648u);\n    RECOMP_REGS_LOCALS\n    if (gp_controls_decode_none(eax,edx,ebx)) { eax=255; esp+=4; RECOMP_RETURN(); }',1),
        ('    eax = 0x004FA4E0u; /* 0x0041F640: mov eax, 0x4fa4e0 */',
         '    eax = gp_controls_encode_none(0x004FA4E0u,ecx,edx,ebx); /* 0x0041F640: mov eax, 0x4fa4e0 */',1),
    ]
    for pc,down in [('465ED3',0),('465F26',1),('465F82',0),('465FBA',1)]:
        marker=f'    RECOMP_CALL(sub_0048373C); /* 0x00{pc}: call 0x48373c */'
        rows.append((marker,f'    eax=gp_controls_pause_key(eax,{down});\n'+marker,1))
    return rows


def archived_c055_hooks():
    rows=[]
    for pc,branch,count in [('4430B2',0,29),('444C8D',1,33),('445CE7',2,14)]:
        marker=f'    RECOMP_CALL(sub_00479F68); /* 0x00{pc}: call 0x479f68 */'
        rows.append((marker,f'    gp_controls_strafe_velocity({branch},ecx,eax,edx,ebp);\n'+marker,count))
    for pc,target,hook,after,count in [
        ('47A5C1','4918FC','edx=gp_controls_strafe_model(ecx,eax,edx);',False,1),
        ('47A5CB','49195C','edx=gp_controls_strafe_position(ecx,eax,edx);',False,1),
        ('43F3E0','479AB0','gp_controls_strafe_camera(ebx);',True,1),
        ('43F432','47BFE4','edx=gp_controls_strafe_response(edx);',False,1),
        ('450446','479B38','eax=gp_controls_strafe_cockpit_matrix(eax);',True,1),
    ]:
        marker=f'    RECOMP_CALL(sub_00{target}); /* 0x00{pc}: call 0x{target.lower()} */'
        rows.append((marker,marker+'\n    '+hook if after else '    '+hook+'\n'+marker,count))
    marker='    RECOMP_CALL(sub_00450400); /* 0x00458A85: call 0x450400 */'
    rows.append((marker,'    { unsigned gp_lean_saved=gp_controls_strafe_cockpit_begin();\n'+marker+'\n    gp_controls_strafe_cockpit_end(gp_lean_saved); }',36))
    return rows

def strafe_hooks():
    rows=[]
    # Apply the slide before the altitude envelope, once PC surge is known.
    # The gunship's original world/local conversion and setter still run.
    for branch, pc, count in [(0, '442DED', 21), (1, '444928', 24)]:
        marker = f'    RECOMP_CALL(sub_0047B698); /* 0x00{pc}: call 0x47b698 */'
        rows.append((marker,marker+f'\n    gp_controls_strafe_flight({branch},1,ecx,ebp);',count))
    for branch, pc, count in [(0, '442EC4', 13), (1, '444AA0', 17)]:
        marker = f'    esi = MEM32(0x531244); /* 0x00{pc}: mov esi, dword ptr [0x531244] */'
        rows.append((marker,f'    gp_controls_strafe_flight({branch},0,ecx,ebp);\n'+marker,count))
    for pc in ('448D23', '448F48'):
        marker=f'    RECOMP_CALL(sub_0047B864); /* 0x00{pc}: call 0x47b864 */'
        rows.append((marker,'    eax=gp_controls_strafe_roll(ecx,eax);\n'+marker,1))
    marker='    RECOMP_CALL(sub_00479F68); /* 0x00445CE7: call 0x479f68 */'
    rows.append((marker,'    gp_controls_strafe_flight(2,0,ecx,ebp);\n'+marker,14))
    return rows

def integrate(directory,extra=()):
    files={p:p.read_text() for p in sorted(directory.glob('recomp_*.c'))}
    # Old exported lifts can contain the C055 renderer wrappers nested inside the
    # camera-tool guard. Strip only those exact older expansions, once.
    for original, prior, _ in archived_c055_hooks():
        files = {p: text.replace(prior, original) for p, text in files.items()}
    report=[]
    for old,new,count in hooks()+strafe_hooks()+list(extra):
        # Collapse only our own exact transformation, then validate all aliases.
        cleaned={p:s.replace(new,old) for p,s in files.items()}
        actual=sum(s.count(old) for s in cleaned.values())
        if actual!=count:raise ValueError(f'Control hook expected {count}, found {actual}: {old}')
        files={p:s.replace(old,new) for p,s in cleaned.items()}
        report.append({'marker':old.strip(),'copies':actual})
    # Validation above precedes every write, so guard failures are non-mutating.
    for p,s in files.items():
        if s==p.read_text():continue
        include='#include "../src/controls.h"\n#include "../src/controls_strafe.h"\n'
        s=s.replace(include,'');marker='#include "recomp_types.h"\n'
        if s.count(marker)!=1:raise ValueError('Missing register header')
        p.write_text(s.replace(marker,marker+include))
    return report

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--generated',type=Path,default=ROOT/'generated');a=ap.parse_args()
    if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=SHA:raise ValueError('Unsupported OEM executable')
    rows=integrate(a.generated)
    (ROOT/'evidence/controls-integration.json').write_text(json.dumps({'original_sha256':SHA,'hooks':rows},indent=2)+'\n')
    print('Verified control integration:',len(rows),'sites')
if __name__=='__main__':main()
