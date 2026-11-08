#!/usr/bin/env python3
"""Guarded native graphics page; retain OEM resource and callback cleanup."""
import argparse,hashlib,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
INCLUDE='#include "../src/graphics_menu.h"\n'
CONTROLS='#include "../src/control_menu.h"\n'
CHOOSER_DRAW='    RECOMP_CALL(sub_0042947C); /* 0x00432ACB: call 0x42947c */\n    RECOMP_FLAGS_IN();'
SKIP_CHOOSER='    if (gp_control_menu_active()) goto L_00432D75;'

def hooks():
    tick='L_0042E8E5:\n'
    draw='    RECOMP_CALL(sub_0042947C); /* 0x0042F93D: call 0x42947c */\n    RECOMP_FLAGS_IN();'
    load='    gp_keyboard_config_loaded();'
    controls='L_00432486:\n'
    panel='L_004296E6:\n'
    alias='L_004328FA:\n    MEM32(0x506EDC) = 4; /* 0x004328FA: mov dword ptr [0x506edc], 4 */\n    eax = MEM32(0x506EDC);'
    return [(alias,alias.replace('    eax =','L_00432904:\n    eax ='),7),
            (controls,controls+'    if (gp_control_menu_tick()) goto L_00432904;\n',2),
            (CHOOSER_DRAW,CHOOSER_DRAW+'\n'+SKIP_CHOOSER,2),
            # The shared callback has finished drawing and positioning the two
            # title words. Only the active controls descriptor omits its panel.
            (panel,panel+'    if (esi==0x5068FCu && gp_control_menu_active()) goto L_00429872;\n',1),
            (tick,tick+'    if (gp_graphics_menu_tick()==1) goto L_0042F6FC;\n',1),
            (draw,draw+'\n    if (gp_graphics_menu_active()) goto L_0043008C;',2),
            (load,load+'\n    gp_graphics_menu_config_loaded();',1)]
def integrate(directory):
    files={p:p.read_text().replace(SKIP_CHOOSER+'\n'+CHOOSER_DRAW,CHOOSER_DRAW)
           for p in sorted(directory.glob('recomp_*.c'))};report=[]
    for old,new,count in hooks():
        cleaned={p:s.replace(new,old) for p,s in files.items()}
        actual=sum(s.count(old) for s in cleaned.values())
        if actual!=count:raise ValueError(f'Graphics seam expected {count}, found {actual}: {old}')
        files={p:s.replace(old,new) for p,s in cleaned.items()};report.append({'marker':old.strip(),'copies':actual})
    for p,s in files.items():
        if 'gp_graphics_menu_' not in s and 'gp_control_menu_' not in s:continue
        marker='#include "recomp_types.h"\n';s=s.replace(INCLUDE,'').replace(CONTROLS,'')
        if s.count(marker)!=1:raise ValueError('Missing unique register header')
        s=s.replace(marker,marker+INCLUDE+(CONTROLS if 'gp_control_menu_' in s else ''))
        if s!=p.read_text():p.write_text(s)
    return report
if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True);ap.add_argument('--generated',type=Path,default=ROOT/'generated');a=ap.parse_args()
    if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=SHA:raise ValueError('Unsupported original EXE')
    report=integrate(a.generated);(ROOT/'evidence/graphics-menu-integration.json').write_text(json.dumps({'original_sha256':SHA,'hooks':report},indent=2)+'\n')
    print('Verified native graphics menu:',sum(x['copies'] for x in report),'source seams')
