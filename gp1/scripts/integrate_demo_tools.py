#!/usr/bin/env python3
"""Guarded OEM seams for mission journaling, native playback and legacy demos."""
import argparse,hashlib,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
INCLUDE='#include "../src/demo_tools.h"\n'
# Original instruction addresses define the journal's stable site numbers.
# The first 51 sites follow model pointers, including the model+1C alias.
# Revision 5 appends three animation/expiry reads through model+7C. The core
# scopes these reads to recorded action, simulation, scan and animation work;
# live rendering and HUD queries remain outside that scope. Do not reorder sites.
VISIBILITY_SITES=(
    (0x404DDE,'eax',0x7D,'test',1),
    (0x407C00,'eax',0x7D,'test',2),
    (0x407CC7,'eax',0x7D,'test',2),
    (0x407D45,'eax',0x7D,'test',2),
    (0x407D84,'eax',0x7D,'test',2),
    (0x407EED,'eax',0x7D,'test',5),
    (0x407FBA,'eax',0x7D,'test',2),
    (0x4081BB,'eax',0x7D,'test',4),
    (0x4082B4,'eax',0x7D,'test',4),
    (0x4082DE,'eax',0x7D,'test',5),
    (0x408359,'eax',0x7D,'test',4),
    (0x4083A7,'eax',0x7D,'test',4),
    (0x40914D,'eax',0x7D,'test',1),
    (0x409175,'eax',0x7D,'test',1),
    (0x40AB7B,'eax',0x7D,'test',1),
    (0x40B891,'eax',0x7D,'test',1),
    (0x40BC5E,'edx',0x7D,'test',1),
    (0x40BE35,'eax',0x7D,'test',1),
    (0x40BF9D,'eax',0x7D,'test',1),
    (0x40C219,'eax',0x7D,'test',1),
    (0x41217E,'eax',0x7D,'test',6),
    (0x412333,'eax',0x7D,'test',1),
    (0x416FCA,'eax',0x7D,'test',1),
    (0x4172F5,'eax',0x7D,'test',5),
    (0x418C9C,'eax',0x7D,'test',1),
    (0x419403,'eax',0x7D,'test',2),
    (0x419524,'eax',0x7D,'lo',1),
    (0x41AC35,'eax',0x7D,'test',2),
    (0x41CF73,'eax',0x7D,'test',6),
    (0x41D568,'eax',0x7D,'test',1),
    (0x41D7B4,'eax',0x7D,'test',1),
    (0x4463F5,'eax',0x7D,'test',10),
    (0x446A5D,'edx',0x7D,'test',17),
    (0x446DF3,'edx',0x7D,'test',17),
    (0x447636,'edx',0x7D,'test',17),
    (0x447790,'edx',0x7D,'test',16),
    (0x4478FB,'edx',0x7D,'test',16),
    (0x448A3D,'edx',0x7D,'test',51),
    (0x449124,'eax',0x7D,'test',1),
    (0x457040,'eax',0x7D,'test',1),
    (0x457452,'eax',0x7D,'test',1),
    (0x45767C,'eax',0x61,'test',11),
    (0x45FD38,'eax',0x7D,'test',17),
    (0x45FE5A,'eax',0x7D,'test',2),
    (0x460251,'eax',0x7D,'test',2),
    (0x460499,'eax',0x7D,'test',3),
    (0x46B673,'eax',0x7D,'lo',3),
    (0x46B836,'eax',0x7D,'hi',3),
    (0x46EB51,'eax',0x7D,'test',1),
    (0x46FD3C,'eax',0x7D,'test',1),
    (0x46FEC6,'eax',0x7D,'test',1),
    # Revision5 appends animation/expiry reads; retain prior site numbers.
    (0x401F5A,'eax',0x1,'test',1),
    (0x40209A,'eax',0x1,'test',16),
    (0x402DB6,'eax',0x1,'lo',16),
)

def visibility_hooks():
    rows=[]
    for site,(pc,register,offset,kind,count) in enumerate(VISIBILITY_SITES):
        operand=f'MEM8({register} + 0x{offset:X})'
        replacement=(f'gp_demo_tools_animation_visibility({register},{operand},{site}u)' if site>=51 else
            f'gp_demo_tools_visibility({operand},{site}u)')
        disasm_offset=str(offset) if offset<10 else f'0x{offset:x}'
        if kind=='test':
            comment=f'    /* test {operand}, 1 */ /* 0x{pc:08X}: test byte ptr [{register} + {disasm_offset}], 1 */\n'
            code=f'    _flag_a = (uint32_t)({operand}) << 24; _flag_b = (uint32_t)(1) << 24;'
            rows.append((comment+code,comment+code.replace(operand,replacement),count))
        else:
            setter,byte=('SET_LO8','dl') if kind=='lo' else ('SET_HI8','dh')
            code=f'    {setter}(edx, {operand}); /* 0x{pc:08X}: mov {byte}, byte ptr [{register} + {disasm_offset}] */'
            rows.append((code,code.replace(operand,replacement),count))
    return rows

def legacy_hooks():
    """The accepted version-1 seams, retained when migrating an existing lift.

    The native frame runner bypasses the original inner replay loop. These
    guards still protect shipped attract streams and preserve old recordings.
    """
    rows=[]
    for address,code in [('45985C','gp_demo_tools_record_open();'),('4598BC','gp_demo_tools_record_write(eax,edx);'),('45990C','gp_demo_tools_record_close();'),('459930','eax=gp_demo_tools_play_buffer();')]:
        marker=f'    RECOMP_ENTER(0x00{address}u);\n    RECOMP_REGS_LOCALS'
        rows.append((marker,marker+'\n    '+code+' esp+=4; RECOMP_RETURN();',1))
    marker='    const uint32_t gp_mask_output = eax;'
    rows.append((marker,marker+'\n    if (gp_demo_tools_input(eax)) { esp+=4; RECOMP_RETURN(); }',1))
    for pc in ['46867B','4686BA']:
        marker=f'    RECOMP_ICALL(MEM32(0x5324A0)); /* 0x00{pc}: call dword ptr [0x5324a0] */'
        rows.append((marker,marker+'\n    gp_demo_tools_capture();',1))
    marker='L_004684D0:\n'
    rows.append((marker,marker+'    if (!MEM32(0x509E68) && (MEM32(0x505350)<1 || MEM32(0x505350)>5)) { MEM32(0x5324B4)=1; MEM32(0x531940)=12; goto L_00468630; }\n',1))
    marker='L_00468516:\n'
    rows.append((marker,marker+'    if (!gp_demo_tools_next(ebx)) goto L_00468630;\n',2))
    marker='    MEM32(0x5324B0) = ecx; /* 0x004685CF: mov dword ptr [0x5324b0], ecx */'
    rows.append((marker,marker+'\n    gp_demo_tools_replay_step();',2))
    marker='    RECOMP_CALL(sub_0047A7DC); /* 0x004685FE: call 0x47a7dc */'
    rows.append((marker,marker+'\n    gp_demo_tools_after_step();',2))
    marker='    if (CMP_G(_flag_a, _flag_b)) goto L_00468586; /* 0x0046857E: jg 0x468586 */'
    rows.append((marker,marker.replace('if (CMP_G','if (gp_demo_tools_mode()!=2 && CMP_G'),2))
    marker='    RECOMP_CALL(sub_0047F888); /* 0x0046863C: call 0x47f888 */'
    rows.append((marker,'    if (!MEM32(0x509E68) && MEM32(0x505350)>=1 && MEM32(0x505350)<=5) {\n'+marker+'\n    }',3))
    marker='L_00458293:\n'
    rows.append((marker,marker+'    gp_demo_tools_restart();\n',36))
    marker='    MEM32(0x5324BC) = eax; /* 0x00458DD0: mov dword ptr [0x5324bc], eax */'
    rows.append((marker,marker+'\n    gp_demo_tools_play_end();',36))
    marker='L_00458881:\n'
    rows.append((marker,marker+'    if (gp_demo_tools_mode()==2) goto L_004588BB;\n',36))
    marker='L_004588D0:\n'
    rows.append((marker,marker+'    gp_demo_tools_stop();\n',36))
    return rows

def hooks():
    rows=legacy_hooks()
    marker='    RECOMP_ENTER(0x004684A0u);\n    RECOMP_REGS_LOCALS'
    rows.append((marker,marker+'\n    if (gp_demo_tools_frame()) { esp+=4; RECOMP_RETURN(); }',1))
    for label in ('00468693','00468742'):
        marker=f'L_{label}:\n'
        rows.append((marker,marker+'    gp_demo_tools_simulation_begin();\n',1))
    # Anchor after the restored flags, rather than inside the simulation call.
    # This keeps recording outside the time-stop wrapper regardless of which
    # integrator runs first. The writer ignores paused/frozen pending captures.
    for next_instruction in (
        '    /* cmp MEM32(0x509E60), 0 */ /* 0x0046869D: cmp dword ptr [0x509e60], 0 */',
        '    eax = MEM32(0x531A1C); /* 0x0046874C: mov eax, dword ptr [0x531a1c] */',
    ):
        marker='    RECOMP_FLAGS_IN();\n'+next_instruction
        rows.append((marker,'    RECOMP_FLAGS_IN();\n'
            '    gp_demo_tools_record_write(MEM32(0x509E90),MEM32(ebp-4));\n'+next_instruction,1))
    marker='L_00458C2A:\n'
    rows.append((marker,marker+'    gp_demo_tools_mission_end();\n',36))
    # Ordinary mission journals include the original opening sequence. The
    # old hidden demo setup bypassed it, which changes the simulated start.
    marker='L_00458484:\n'
    rows.append((marker,marker+'    if (gp_demo_tools_version()==2 && gp_demo_tools_mode()==2) goto L_00458496;\n',36))
    marker='L_0044CBC5:\n'
    rows.append((marker,marker+'    if (gp_demo_tools_mode()==2) goto L_0044CC1F;\n',2))
    marker='    RECOMP_ENTER(0x00482540u);\n    RECOMP_REGS_LOCALS'
    rows.append((marker,marker+'\n    uint32_t gp_demo_clock;\n'
        '    if (gp_demo_tools_clock(&gp_demo_clock)) { eax=gp_demo_clock; esp+=4; RECOMP_RETURN(); }',1))
    # Scan completion can execute mission actions inside the original HUD.
    # Journal that event at its semantic call, including lifted block aliases.
    # The native capture helpers preserve guest registers and exported flags.
    marker='    RECOMP_CALL(sub_00464238); /* 0x0044F3E6: call 0x464238 */'
    rows.append((marker,'    gp_demo_tools_scan_begin(eax,edx);\n'+marker+'\n'
        '    gp_demo_tools_scan_end();',31))
    # Only the actual function entry has a fresh return address to pop. Block
    # aliases enter with the original frame and must retain their own epilogue.
    marker='    RECOMP_ENTER(0x0044F228u);\n    RECOMP_REGS_LOCALS'
    rows.append((marker,marker+'\n    if (gp_demo_tools_mode()==2) { esp+=4; RECOMP_RETURN(); }',1))
    # Animation updates occur outside the input/event runner, but their car
    # orientation writes feed traffic avoidance. Journal the original cadence.
    marker='    RECOMP_CALL(sub_00402038); /* 0x0045896D: call 0x402038 */'
    rows.append((marker,'    if (gp_demo_tools_mode()!=2 || gp_demo_tools_version()!=2) {\n'
        '    gp_demo_tools_animation_begin(eax);\n'+marker+'\n'
        '    gp_demo_tools_animation_end();\n    } else { RECOMP_FLAGS_OUT(); }',36))
    marker='    RECOMP_CALL(sub_00405F78); /* 0x0047AEF2: call 0x405f78 */'
    rows.append((marker,'    if (gp_demo_tools_effect_begin(eax,edx,ebx,ecx,MEM32(esp))) {\n'
        +marker+'\n    gp_demo_tools_effect_end();\n    } else { esp+=4; RECOMP_FLAGS_OUT(); }',15))
    marker='    RECOMP_CALL(sub_00405A5C); /* 0x0047AD9C: call 0x405a5c */'
    rows.append((marker,'    if (gp_demo_tools_linked_effect_begin(eax,edx,ebx,ecx)) {\n'
        +marker+'\n    gp_demo_tools_effect_end();\n    } else { RECOMP_FLAGS_OUT(); }',7))
    # The parent constructor assigns allegiance at 409973, after its child
    # builder first branches on byte +110. Match the virgin allocation here.
    marker='    RECOMP_CALL(sub_00411924); /* 0x004097A9: call 0x411924 */'
    rows.append((marker,'    MEM8(eax + 0x110) = 0; /* Initial attachment allegiance before 409973. */\n'+marker,11))
    return rows+visibility_hooks()

def integrate(directory):
    files={p:p.read_text() for p in sorted(directory.glob('recomp_*.c'))};report=[]
    if not files:raise ValueError('No generated sources')
    # Migrate the earlier plain journal wrappers at the three animation seams.
    # All expected source counts are still checked before writing any file.
    for site,(pc,register,offset,kind,count) in enumerate(VISIBILITY_SITES):
        if site<51:continue
        operand=f'MEM8({register} + 0x{offset:X})'
        previous=f'gp_demo_tools_visibility({operand},{site}u)'
        files={p:s.replace(previous,operand) for p,s in files.items()}
    for old,new,count in hooks():
        cleaned={p:s.replace(new,old) for p,s in files.items()}
        actual=sum(s.count(old) for s in cleaned.values())
        if actual!=count:raise ValueError(f'Demo seam expected {count}, found {actual}: {old}')
        files={p:s.replace(old,new) for p,s in cleaned.items()};report.append({'marker':old,'copies':actual})
    prepared={}
    for p,s in files.items():
        if 'gp_demo_tools_' not in s:continue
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
    (ROOT/'evidence/demo-tools-integration.json').write_text(json.dumps({'original_sha256':SHA,'hooks':report},indent=2)+'\n')
    print('Verified demo restoration:',sum(x['copies'] for x in report),'source seams')
