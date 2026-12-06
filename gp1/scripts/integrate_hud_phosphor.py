#!/usr/bin/env python3
"""Scope reviewed phosphor primitives and requested HUD layout owners."""
import argparse,hashlib,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
INCLUDE='#include "../src/render/native_render.h"\n'
def integrate(directory):
    files={p:p.read_text() for p in directory.glob('recomp_*.c')};report=[]
    groups=[('44C85F','44C85F','GP_HUD_SHIELD'),('44C86F','44C86F','GP_HUD_RADAR'),
            ('44C876','44C876','GP_HUD_HEADING'),('44C88B','44C892','GP_HUD_WEAPONS'),
            ('44CA09','44CA10','GP_HUD_ALTITUDE')]
    # Remove only our own wrappers before exact original-call validation.
    for _,_,group in groups:
        files={p:s.replace(f'    gp_render_hud_layout_begin({group});\n','') for p,s in files.items()}
    files={p:s.replace('    gp_render_hud_layout_end();\n','') for p,s in files.items()}
    for enabled in (0,1):
        files={p:s.replace(f'    gp_render_hud_number_scope({enabled});\n','') for p,s in files.items()}
    for pc,target in [('44C884','45570C'),('44C892','4534FC')]:
        old=f'    RECOMP_CALL(sub_00{target}); /* 0x00{pc}: call 0x{target.lower()} */'
        new='    gp_render_hud_scope(1);\n'+old+'\n    gp_render_hud_scope(0);'
        files={p:s.replace(new,old) for p,s in files.items()}
        count=sum(s.count(old) for s in files.values())
        if count!=1:raise ValueError(f'Expected one audited HUD caller {pc}, found {count}')
        files={p:s.replace(old,new) for p,s in files.items()}
        report.append({'call':pc,'owner':target,'copies':count})
    for first,last,group in groups:
        for pc,before in [(first,True),(last,False)]:
            lines=[line for s in files.values() for line in s.splitlines(True)
                   if 'RECOMP_CALL(' in line and f'/* 0x00{pc}: call ' in line]
            if len(lines)!=1:raise ValueError(f'Expected one layout boundary {pc}, found {len(lines)}')
            old=lines[0];new=(f'    gp_render_hud_layout_begin({group});\n'+old if before else old+'    gp_render_hud_layout_end();\n')
            files={p:s.replace(old,new) for p,s in files.items()}
        report.append({'layout':group,'first_call':first,'last_call':last})
    for pc in ('453066','45320E'):
        old=f'    RECOMP_CALL(sub_0044B854); /* 0x00{pc}: call 0x44b854 */'
        if sum(s.count(old) for s in files.values())!=1:raise ValueError(f'Expected one shield-number caller {pc}')
        new='    gp_render_hud_number_scope(1);\n'+old+'\n    gp_render_hud_number_scope(0);'
        files={p:s.replace(old,new) for p,s in files.items()}
        report.append({'shield_number_call':pc})
    for p,s in files.items():
        if not any(name in s for name in ('gp_render_hud_scope','gp_render_hud_layout_begin','gp_render_hud_number_scope')):continue
        if INCLUDE not in s:s=INCLUDE+s
        if s!=p.read_text():p.write_text(s)
    return report
if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--generated',type=Path,default=ROOT/'generated');args=ap.parse_args()
    if hashlib.sha256(args.exe.read_bytes()).hexdigest()!=SHA:raise ValueError('Unsupported original executable')
    report=integrate(args.generated)
    (ROOT/'evidence/hud-phosphor-integration.json').write_text(json.dumps({'original_sha256':SHA,'scoped_calls':report},indent=2)+'\n')
    print('Verified two dynamic HUD scopes and five layout groups')
