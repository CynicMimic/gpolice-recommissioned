#!/usr/bin/env python3
"""Connect the remaster to the existing OEM rate and sound-load paths."""
import argparse
from pathlib import Path

INCLUDE='#include "../src/audio_remaster.h"\n'
RATE='MEM32(0x8007EC) = esi; /* 0x004A73BB: mov dword ptr [0x8007ec], esi */'
LOAD='RECOMP_CALL(sub_004A7E6C); /* 0x004A9E16: call 0x4a7e6c */'

def integrate(directory):
    changes={}
    for part,old,new,count in [(108,RATE,RATE.replace('= esi;','= gp_audio_remaster_rate(esi);'),2),
                               (109,RATE,RATE.replace('= esi;','= gp_audio_remaster_rate(esi);'),1),
                               (111,LOAD,LOAD.replace('sub_004A7E6C','gp_audio_remaster_load'),1)]:
        path=directory/f'recomp_{part:04}.c'
        contents=path.read_text()
        source=contents.replace(INCLUDE,'').replace(new,old)
        header='#include "recomp_types.h"\n'
        if source.count(old)!=count or source.count(header)!=1:
            raise ValueError(f'Unexpected OEM sound seam in {path.name}')
        out=source.replace(header,header+INCLUDE).replace(old,new)
        if out!=contents: changes[path]=out
    for path,out in changes.items():path.write_text(out)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('generated',type=Path)
    integrate(p.parse_args().generated)
