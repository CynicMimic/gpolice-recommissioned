#!/usr/bin/env python3
"""Native C033/C035 vector text, C037 map scale and pause label corrections."""
import argparse
import hashlib
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
HEADER='#include "recomp_types.h"\n'
INCLUDE='#include "../src/render/hud_text.h"\n#include "../src/render/map_text.h"\n#include "../src/render/frontend_background.h"\n'
RENDER_INCLUDE='#include "../src/render/native_render.h"\n'
ENTRIES={
    0x458ea4:'    gp_frontend_loading_scope(1);\n',
    0x44c184:'    if (gp_hud_text_entry(eax, edx, ebx, ecx, esp)) { esp += 16; RECOMP_RETURN(); }\n',
    0x45e68c:'    if (gp_map_text_entry(eax, edx, ebx, ecx, esp, 0)) { esp += 16; RECOMP_RETURN(); }\n',
    0x45e758:'    if (gp_map_text_entry(eax, edx, ebx, ecx, esp, 1)) { esp += 16; RECOMP_RETURN(); }\n',
    0x45e638:'    { uint32_t _gp_width; if (gp_map_text_width(eax, &_gp_width)) { eax = _gp_width; esp += 4; RECOMP_RETURN(); } }\n',
}
# Exact30 C037 operand sites; duplicate count covers generated overlap aliases.
SCALES=[(0x45ac48,1),(0x45ac5c,1),(0x45af4b,1),(0x45b05a,6),(0x45d83d,14),(0x45d8a2,14),
 (0x45db38,1),(0x45db74,3),(0x45dbd9,3),(0x45dc22,3),(0x45dc67,4),(0x45dc83,4),(0x45dcea,5),
 (0x45dd33,5),(0x45dd96,6),(0x45ddd7,6),(0x45ddf3,6),(0x45df55,1),(0x45df62,1),(0x45df96,1),
 (0x45dfce,1),(0x45e03a,1),(0x45e075,1),(0x45e082,1),(0x45e136,1),(0x45e16a,1),(0x45e1d2,1),
 (0x45e20c,1),(0x45e219,1),(0x45b199,1)]
def hooks():
    result=[]
    for pc,insertion in ENTRIES.items():
        old=f'    RECOMP_ENTER(0x{pc:08X}u);\n    RECOMP_REGS_LOCALS\n';result.append((old,old+insertion,1))
    for pc,count in SCALES:
        register='edx' if pc==0x45d83d else 'eax' if pc==0x45b199 else 'ecx'
        old=f'    {register} = MEM32(0x531F9E); /* 0x{pc:08X}: mov {register}, dword ptr [0x531f9e] */'
        new=old.replace('MEM32(0x531F9E)',f'gp_map_scale_word(MEM32(0x531F9E), {int(pc>=0x45dad0)})')
        result.append((old,new,count))
    for pc in (0x466be3,0x466c3c):
        old=f'    PUSH32(esp, 0x28u); /* 0x{pc:08X}: push 0x28 */'
        result.append((old,old.replace('0x28u','0x64u'),9))
    old='    ecx = MEM32(0x532488); /* 0x0046712B: mov ecx, dword ptr [0x532488] */'
    result.append((old,old.replace('MEM32(0x532488)','MEM32(0x532490)'),11))
    old='    RECOMP_FLAGS_OUT(); esp += 4; RECOMP_RETURN(); /* 0x0045972F: ret  */'
    result.append((old,'    gp_frontend_loading_scope(0);\n'+old,2))
    # All five startup movie calls, skip flags and the no-intro branch converge
    # here. Later campaign/attract movies and mission returns do not rearm it.
    old='L_0042862E:\n'
    result.append((old,old+'    gp_render_startup(0);\n',1))
    return result
def integrate(directory):
    replacements=hooks();files={}
    for p in sorted(directory.glob('recomp_*.c')):
        s=p.read_text()
        if any(old in s or new in s for old,new,count in replacements):files[p]=s
    if not files:raise ValueError('No generated presentation seams')
    report=[]
    for old,new,count in replacements:
        cleaned={p:s.replace(new,old) for p,s in files.items()}
        found=sum(s.count(old) for s in cleaned.values())
        if found!=count:raise ValueError(f'Presentation seam expected{count}, found{found}: {old}')
        files={p:s.replace(old,new) for p,s in cleaned.items()};report.append({'seam':old.strip(),'copies':found})
    prepared={}
    for p,s in files.items():
        s=s.replace(INCLUDE,'').replace('#include \"../src/render/hud_text.h\"\n#include \"../src/render/map_text.h\"\n','')
        if s.count(HEADER)!=1:raise ValueError('Unknown generated register header: '+p.name)
        s=s.replace(RENDER_INCLUDE,'')
        prepared[p]=s.replace(HEADER,HEADER+INCLUDE+(RENDER_INCLUDE if 'gp_render_startup(0);' in s else ''))
    for p,s in prepared.items():
        if s!=p.read_text():p.write_text(s)
    return report
def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--generated',type=Path,default=ROOT/'generated');ap.add_argument('--report',type=Path,default=ROOT/'evidence/presentation-integration.json')
    a=ap.parse_args()
    if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=SHA:raise ValueError('Unsupported original OEM executable')
    report=integrate(a.generated);a.report.write_text(json.dumps({'original_sha256':SHA,'hooks':report},indent=2)+'\n')
    print('Verified native presentation:',sum(r['copies'] for r in report),'source changes')
if __name__=='__main__':main()
