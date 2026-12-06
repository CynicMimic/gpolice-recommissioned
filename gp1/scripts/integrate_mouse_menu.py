#!/usr/bin/env python3
"""Restore the existing OEM Mouse settings screen in generated C source."""
import argparse
import hashlib
import json
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
HEADER='#include "recomp_types.h"\n'
INCLUDE='#include "../src/mouse_menu.h"\n'
def keep_original(old):return '    if (!gp_mouse_menu_available()) {\n'+old+'\n    }'
def call(pc,target):return f'    RECOMP_CALL(sub_00{target}); /* 0x00{pc}: call 0x{target.lower()} */'
def hooks():
    rows=[]
    old='    if (CMP_L(_flag_a, _flag_b)) goto L_0042CF3B; /* 0x0042CE84: jl 0x42cf3b */'
    new='    if (CMP_L(_flag_a, _flag_b) && !gp_mouse_menu_pointer_activity((int32_t)MEM32(ebp-12), (int32_t)MEM32(ebp-8), MEM32(0x5052F4))) goto L_0042CF3B; /* native Mouse activity at42CE84 */'
    rows.append((old,new,1))
    # The OEM pages share one rectangle hit test and cursor draw. Let their
    # normal arrow-key path own selection while the controller is active.
    old='    SET_LO8(ebx, LO8(edx)); /* 0x0042D00E: mov bl, dl */'
    rows.append((old,old.replace('LO8(edx)', 'gp_menu_uses_gamepad() ? 0 : LO8(edx)'),1))
    old='    ecx = MEM32(0x5052E4); /* 0x0042CF73: mov ecx, dword ptr [0x5052e4] */'
    rows.append((old,old.replace('= MEM32','= gp_menu_uses_gamepad() ? 0 : MEM32'),1))
    for pc,count in [('4324CD',2),('432762',4)]:
        old=f'    MEM8(0x506923) = (uint8_t)(2); /* 0x00{pc}: mov byte ptr [0x506923], 2 */'
        rows.append((old,keep_original(old),count))
    old='''    _flag_a = (uint32_t)(0) << 24; _flag_b = (uint32_t)(0) << 24;
    SET_LO8(ebx, 0); /* 0x00432821: xor bl, bl */
    _cf = 0;
    _flag_k = FK_NARROW(FK_TEST, 24);
    MEM8(0x506923) = (uint8_t)(LO8(ebx)); /* 0x00432823: mov byte ptr [0x506923], bl */'''
    rows.append((old,keep_original(old),8))
    old='''    _flag_a = (uint32_t)(edi); _flag_b = (uint32_t)(edi);
    _cf = (uint32_t)((uint32_t)(_flag_a + _flag_b) < (uint32_t)_flag_a);
    edi = edi + edi; /* 0x00432C73: add edi, edi */
    _flag_k = FK_ADD;'''
    rows.append((old,keep_original(old),7))
    old='''    _flag_a = (uint32_t)(0) << 24; _flag_b = (uint32_t)(0) << 24;
    SET_LO8(ecx, 0); /* 0x0043283B: xor cl, cl */
    _cf = 0;
    _flag_k = FK_NARROW(FK_TEST, 24);'''
    rows.append((old,'    if (gp_mouse_menu_available()) { SET_LO8(ecx, 1); } else {\n'+old+'\n    }',8))
    old='''    /* cmp MEM8(0x506923), 0 */ /* 0x0043285B: cmp byte ptr [0x506923], 0 */
    _flag_a = (uint32_t)(MEM8(0x506923)) << 24; _flag_b = (uint32_t)(0) << 24;
    _cf = (uint32_t)CMP_B(_flag_a, _flag_b);
    _flag_k = FK_NARROW(FK_CMP, 24);
    if (CMP_NE(_flag_a, _flag_b)) goto L_004328A6; /* 0x00432862: jne 0x4328a6 */'''
    new=old.replace('(uint32_t)(0) << 24','(uint32_t)(gp_mouse_menu_available()?1:0) << 24').replace('if (CMP_NE(_flag_a, _flag_b))','if (gp_mouse_menu_available()?CMP_A(_flag_a, _flag_b):CMP_NE(_flag_a, _flag_b))')
    rows.append((old,new,8))
    old='    edx = 0xE0u; /* 0x00432883: mov edx, 0xe0 */'
    rows.append((old,'    edx = 0xE0u + (gp_mouse_menu_available()?MEM8(0x506923):0); /* native chooser identity at432883 */',8))
    for pc,target,helper,count in [('433744','43DFC0','gp_mouse_menu_commit',10),('432F1B','43929C','gp_mouse_menu_save',1)]:
        old=call(pc,target);rows.append((old,f'    {helper}();\n'+old,count))
    old=call('4335D1','43DD50');rows.append((old,'    if (!gp_mouse_menu_defaults()) {\n'+old+'\n    } else { RECOMP_FLAGS_OUT(); }',10))
    return rows
CALLBACKS=[('4321E0','controller',('432465','432485','432914')),('432D80','settings',('4348A5',))]
def callback(source,address,kind,returns):
    match=re.search(r'void sub_00'+address+r'\(void\) \{.*?(?=\nvoid sub_|\Z)',source,re.S)
    if not match:return source,0
    body=match[0];entry=f'    RECOMP_ENTER(0x00{address}u);\n    RECOMP_REGS_LOCALS'
    before=f'    gp_mouse_menu_{kind}_before();\n';after=f'    gp_mouse_menu_{kind}_after();\n'
    body=body.replace(before,'').replace(after,'')
    if body.count(entry)!=1:raise ValueError('Missing unique menu callback entry '+address)
    body=body.replace(entry,entry+'\n'+before.rstrip('\n'))
    for pc in returns:
        marker=f'    RECOMP_FLAGS_OUT(); esp += 4; RECOMP_RETURN(); /* 0x00{pc}: ret  */'
        if body.count(marker)!=1:raise ValueError('Missing menu callback return '+pc)
        body=body.replace(marker,after+marker)
    return source[:match.start()]+body+source[match.end():],1+len(returns)
def integrate(directory):
    files={p:p.read_text() for p in sorted(directory.glob('recomp_*.c'))}
    if not files:raise ValueError('No generated sources')
    report=[]
    for old,new,count in hooks():
        cleaned={p:s.replace(new,old) for p,s in files.items()};actual=sum(s.count(old) for s in cleaned.values())
        if actual!=count:raise ValueError(f'Mouse-menu hook expected {count}, found {actual}: {old}')
        files={p:s.replace(old,new) for p,s in cleaned.items()};report.append({'marker':old.strip(),'copies':actual})
    for address,kind,returns in CALLBACKS:
        found=0;copies=0
        for p,s in files.items():
            files[p],count=callback(s,address,kind,returns)
            if count:found+=1;copies+=count
        if found!=1:raise ValueError('Missing unique callback function '+address)
        report.append({'callback':address,'copies':copies})
    prepared={}
    for p,s in files.items():
        if 'gp_mouse_menu_' not in s:continue
        if s.count(HEADER)!=1 or s.count(INCLUDE)>1:raise ValueError('Unexpected menu headers in '+p.name)
        prepared[p]=s if INCLUDE in s else s.replace(HEADER,HEADER+INCLUDE)
    for p,s in prepared.items():
        if s!=p.read_text():p.write_text(s)
    return report
def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--generated',type=Path,default=ROOT/'generated')
    ap.add_argument('--report',type=Path,default=ROOT/'evidence/mouse-menu-integration.json');a=ap.parse_args()
    if hashlib.sha256(a.exe.read_bytes()).hexdigest()!=SHA:raise ValueError('Unsupported original OEM executable')
    report=integrate(a.generated);a.report.write_text(json.dumps({'original_sha256':SHA,'hooks':report},indent=2)+'\n')
    print('Verified native mouse-menu integration:',sum(r['copies'] for r in report),'source changes')
if __name__=='__main__':main()
