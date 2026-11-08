#!/usr/bin/env python3
"""Restore verified OEM callbacks discarded by heuristic function discovery.

These are compiled original instructions, never runtime interpretation or stubs.
The registration instructions and original image identity are checked first.
"""
from pathlib import Path
import argparse, hashlib, json, re, sys
ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
# Explicit stored callback addresses in the original instruction stream. The
# five gameplay entries begin with Watcom's push ecx/esi/edi/ebp sequence; the
# final entry is an original exception callback. They were pruned as weak
# candidates, despite their callers explicitly storing these exact addresses.
REGISTRATIONS=((0x4077c4,0x407f9c),(0x416656,0x417d08),(0x45f6e6,0x45f71c),
               (0x45f351,0x460220),(0x46b5ca,0x46b61c),(0x4e7e61,0x4e7c73))
# These sites pass the exact callback address in EAX to the OEM scheduler.
# Function discovery starts at an overlapping false instruction at 43B760 and
# misses the actual 53 51 52 56 57 55 prologue at 43B7C0.
# The last two sites remove this callback (4010DC), whereas the first four
# insert it (401054). Guard both operations so this dispatch entry survives
# a fresh lift regardless of which menu path first invokes it.
IMMEDIATE_CALLBACK_SITES=((0x426eea,0x43b7c0,0x426efc,0x401054),
                          (0x42a656,0x43b7c0,0x42a668,0x401054),
                          (0x42c8a5,0x43b7c0,0x42c8b0,0x401054),
                          (0x430303,0x43b7c0,0x43030a,0x401054),
                          (0x43b829,0x43b7c0,0x43b83d,0x4010dc),
                          (0x43b8a5,0x43b7c0,0x43b8aa,0x4010dc))
START='/* BEGIN verified OEM callbacks */'
END='/* END verified OEM callbacks */'

def integrate(exe,generated):
    if hashlib.sha256(exe.read_bytes()).hexdigest()!=SHA:raise ValueError('Unsupported OEM executable')
    sys.path.insert(0,str(ROOT/'third_party/pcrecomp'))
    from tools.lift.translator import load_pe,Disassembler,Lifter
    from capstone.x86 import X86_OP_MEM,X86_OP_IMM,X86_OP_REG,X86_REG_EAX
    info,data,iat=load_pe(str(exe));dis=Disassembler(data,info.image_base,info.sections)
    hp=generated/'recomp_funcs.h';dp=generated/'recomp_dispatch.c';cp=generated/'recomp_callbacks.c'
    header=hp.read_text();dispatch=dp.read_text()
    owned=set()
    if START in header:
        block=header[header.index(START):header.index(END)+len(END)]
        owned={int(x,16) for x in re.findall(r'void sub_([0-9A-F]{8})\(void\)',block)}
        header=header.replace(block,'').rstrip()+'\n'
    entries={int(a,16):n for a,n in re.findall(r'\{ 0x([0-9A-F]+)u, (\w+) \}',dispatch) if int(a,16) not in owned}
    baseline=set(entries);functions={};registrations=[]
    for pc,target in REGISTRATIONS:
        ins=next(dis.disassemble_at(pc,16))
        if not (ins.address==pc and ins.mnemonic=='mov' and len(ins.operands)==2 and
                ins.operands[0].type==X86_OP_MEM and ins.operands[1].type==X86_OP_IMM and
                ins.operands[1].imm==target):raise ValueError(f'Callback registration changed at {pc:x}')
        registrations.append({'source':hex(pc),'target':hex(target),'bytes':ins.bytes.hex(),'instruction':ins.mnemonic+' '+ins.op_str})
    for pc,target,call_pc,callee in IMMEDIATE_CALLBACK_SITES:
        ins=next(dis.disassemble_at(pc,16))
        if not (ins.address==pc and ins.mnemonic=='mov' and len(ins.operands)==2 and
                ins.operands[0].type==X86_OP_REG and ins.operands[0].reg==X86_REG_EAX and
                ins.operands[1].type==X86_OP_IMM and ins.operands[1].imm==target):
            raise ValueError(f'Immediate callback registration changed at {pc:x}')
        call=next(dis.disassemble_at(call_pc,16))
        if not (call.address==call_pc and call.mnemonic=='call' and
                len(call.operands)==1 and call.operands[0].type==X86_OP_IMM and
                call.operands[0].imm==callee):
            raise ValueError(f'Immediate callback scheduler call changed at {call_pc:x}')
        registrations.append({'source':hex(pc),'target':hex(target),'bytes':ins.bytes.hex(),
                              'instruction':ins.mnemonic+' '+ins.op_str,
                              'scheduler_call':hex(call_pc),'scheduler_target':hex(callee),
                              'operation':'insert' if callee==0x401054 else 'remove'})
    pending=[target for pc,target in REGISTRATIONS if target not in baseline]
    pending.extend(target for pc,target,_,_ in IMMEDIATE_CALLBACK_SITES if target not in baseline)
    while pending:
        target=pending.pop()
        if target in baseline or target in functions:continue
        if len(functions)>=128:raise ValueError('Unexpected callback dependency expansion')
        f=dis.disassemble_function(target,iat)
        if not f or not f.blocks:raise ValueError(f'Cannot decode callback {target:x}')
        if target==0x43b7c0:
            prologue=b'\x53\x51\x52\x56\x57\x55\x89\xe5'
            actual=b''.join(i.bytes for i in dis.disassemble_at(target,len(prologue)))[:len(prologue)]
            if actual!=prologue:raise ValueError('OEM scheduler callback prologue changed')
        functions[target]=f
        pending.extend(t for t in f.calls_to if t not in baseline and dis.is_code_address(t))
    lifter=Lifter(iat_map=iat)
    bodies=[]
    for addr,f in sorted(functions.items()):
        body=lifter.lift_function(f)
        if any(s in body for s in ('UNIMPLEMENTED','ERROR lifting','/* FAILED */')):
            raise ValueError(f'Unsupported instruction in verified callback {addr:x}')
        bodies.append(body);entries[addr]=f.name
    source='/* Generated verified OEM callbacks; see scripts/integrate_callbacks.py. */\n#define RECOMP_GENERATED_CODE\n#include "recomp_types.h"\n#include <math.h>\n#include <string.h>\n\n'+'\n\n'.join(bodies)+'\n'
    # Refuse unresolved direct calls/tails before writing any generated file.
    for name in re.findall(r'RECOMP_CALL\((sub_[0-9A-F]+)\)',source):
        if int(name[4:],16) not in entries:raise ValueError('Missing callback dependency '+name)
    for target in re.findall(r'RECOMP_ITAIL\(0x([0-9A-F]+)u?\)',source):
        if int(target,16) not in entries:raise ValueError('Missing callback tail '+target)
    header=re.sub(r'/\* \d+ recompiled functions \*/',f'/* {len(entries)} recompiled functions */',header)
    header+='\n'+START+'\n'+''.join(f'void {f.name}(void);  /* 0x{a:08X} */\n' for a,f in sorted(functions.items()))+END+'\n'
    dispatch='/* Auto-generated dispatch table - DO NOT EDIT */\n\n#include "recomp_types.h"\n#include "recomp_funcs.h"\n\nconst recomp_dispatch_entry_t recomp_dispatch_table[] = {\n'+''.join(f'    {{ 0x{a:08X}u, {n} }},\n' for a,n in sorted(entries.items()))+'};\n\n'+f'const uint32_t recomp_dispatch_count = {len(entries)};\n'
    report={'original_sha256':SHA,'registrations':registrations,'functions':[{'address':hex(a),'end':hex(f.end),'instructions':f.num_instructions,'calls':list(map(hex,sorted(f.calls_to)))} for a,f in sorted(functions.items())],'dispatch_count':len(entries),'source_sha256':hashlib.sha256(source.encode()).hexdigest()}
    for path,text in ((cp,source),(hp,header),(dp,dispatch)):
        if not path.exists() or path.read_text()!=text:path.write_text(text)
    return report

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--exe',type=Path,required=True);ap.add_argument('--generated',type=Path,default=ROOT/'generated');a=ap.parse_args()
    report=integrate(a.exe,a.generated)
    (ROOT/'evidence/callback-integration.json').write_text(json.dumps(report,indent=2)+'\n')
    print('Verified callbacks:',len(report['functions']),'compiled bodies;',report['dispatch_count'],'dispatch entries')
if __name__=='__main__':main()
