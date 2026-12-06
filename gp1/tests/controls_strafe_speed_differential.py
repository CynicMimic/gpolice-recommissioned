#!/usr/bin/env python3
"""Compare C055 native speed budgets with unchanged OEM instruction blocks.

This is a bounded numeric check, not a game or mission launch. The runtime does
not depend on Unicorn; only this independent test executes reference bytes.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess

import pefile
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn.x86_const import UC_X86_REG_EBX, UC_X86_REG_ECX, UC_X86_REG_EIP

ROOT=Path(__file__).resolve().parents[1]
SHA='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25'
BLOCKS=((0x442b1b,0x442bd5),(0x444673,0x44471e))

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--exe',type=Path,required=True)
    ap.add_argument('--out',type=Path,required=True)
    a=ap.parse_args()
    raw=a.exe.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=SHA:raise ValueError('Unsupported original executable')
    pe=pefile.PE(data=raw)
    a.out.mkdir(parents=True,exist_ok=True)
    executable=a.out/'speed-fixtures';fixtures=a.out/'speed-fixtures.bin'
    subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-I'+str(ROOT/'src'),
                    str(ROOT/'tests/controls_strafe_speed.c'),'-lm','-o',str(executable)],check=True)
    subprocess.run([str(executable),str(fixtures)],check=True)
    reference=Uc(UC_ARCH_X86,UC_MODE_32);reference.mem_map(0x400000,0x300000)
    blocks=[]
    for start,end in BLOCKS:
        code=pe.get_data(start-0x400000,end-start);reference.mem_write(start,code)
        blocks.append({'start':hex(start),'end_exclusive':hex(end),'bytes':len(code),
                       'sha256':hashlib.sha256(code).hexdigest()})
    rows=list(struct.iter_unpack('<6i',fixtures.read_bytes()))
    failures=[]
    for branch,pitch,demand,mode,state,native in rows:
        reference.reg_write(UC_X86_REG_ECX,0x600000)
        reference.mem_write(0x5095b6,struct.pack('<h',pitch))
        reference.mem_write(0x60017b,struct.pack('<h',demand))
        reference.mem_write(0x60017f,bytes((state,mode)))
        start,end=BLOCKS[branch];reference.emu_start(start,end,count=1000)
        assert reference.reg_read(UC_X86_REG_EIP)==end
        original=struct.unpack('<i',struct.pack('<I',reference.reg_read(UC_X86_REG_EBX)))[0]
        if original!=native:failures.append({'input':[branch,pitch,demand,mode,state],
                                           'original':original,'native':native})
    result={'scope':'Both bounded OEM target-speed blocks; 9 signed pitches, 13 throttle demands, 2 modes, 8 states per branch. Does not establish full native flight or visual acceptance.',
            'original_sha256':SHA,'blocks':blocks,'case_count':len(rows),
            'passed':len(rows)-len(failures),'failed':len(failures),'failures':failures}
    (a.out/'results.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))
    return bool(failures)

if __name__=='__main__':raise SystemExit(main())
