#!/usr/bin/env python3
"""Exercise the numerical impact blocks selected by the original controlled vehicle."""
import argparse
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile

from disc_assets import MissionDisc, ROOT
from collision_assets import sector_data
from collision_verify import Retail
from pal_disc import DEFAULT_CUE
from steering_assets import export_steering

# velocity -> projected normal and source-specific reflection/cap.
BLOCKS={
    3038:('story-01',0x8010e4ec,0x8010e578,0x8010e8c4,0x8010e940),
    3365:('bonus-01',0x8010e4ec,0x8010e578,0x8010e8c4,0x8010e940),
    3483:('story-14',0x80120dfc,0x80120e88,0x80121210,0x80121308),
    953:('story-25',0x800ba0d0,0x800ba15c,0x800ba4bc,0x800ba55c),
    782:('story-21',0x80121850,0x801221b4),
}


def reference(oracle,model,velocity,normal,yaw,previous):
    sp=0x801ffa00
    r=oracle.regs
    cpu=oracle.cpu
    cpu.reg_write(r.UC_MIPS_REG_SP,sp)
    oracle.cpu.mem_write(0x110c,struct.pack('<3h',*normal))
    blocks=BLOCKS[model][1:]
    if model==782:
        cpu.reg_write(r.UC_MIPS_REG_S4,0x80001100)
        cpu.reg_write(r.UC_MIPS_REG_S2,sp+0x30)
        oracle.put(sp+0x30,*velocity)
        cpu.mem_write(0x126228,struct.pack('<H',yaw))
        cpu.mem_write(0xb2ed4,struct.pack('<H',previous))
        cpu.emu_start(*blocks,count=5000)
        return [*oracle.get(sp+0x30,'<3i'),*oracle.get(0x126228,'<H')]
    cpu.reg_write(r.UC_MIPS_REG_S5,0x80001100)
    cpu.reg_write(r.UC_MIPS_REG_S0,sp+0x28)
    oracle.put(sp+0x28,*velocity)
    cpu.emu_start(*blocks[:2],count=600)
    cpu.emu_start(*blocks[2:],count=600)
    return [*oracle.get(sp+0x28,'<3i'),yaw]


def main():
    arg=argparse.ArgumentParser(description=__doc__)
    arg.add_argument('--cue',type=Path,default=Path(DEFAULT_CUE))
    arg.add_argument('--retail-collection',type=Path)
    arg.add_argument('--report',type=Path)
    args=arg.parse_args()
    if args.report and not args.retail_collection:arg.error('--report requires --retail-collection')
    disc=MissionDisc(args.cue)
    _,planes=sector_data(disc,4864,4872)
    rng=random.Random(29160)
    results={}
    with tempfile.TemporaryDirectory() as tmp:
        tmp=Path(tmp)
        export_steering(disc,tmp)
        src=Path(__file__).parent
        subprocess.run(['c++','-std=c++17','-O2',src/'tests/collision_vehicles.cpp',src/'collision.cpp',
                        src/'steering.cpp',src/'steering_road.cpp',src/'steering_traffic.cpp','-o',tmp/'probe'],check=True)
        for model,(slot,*_) in BLOCKS.items():
            oracle=Retail(args.retail_collection/slot/'neutral.ram') if args.retail_collection else None
            digest=hashlib.sha256()
            cases=[]
            for i in range(500):
                velocity=[rng.randint(-18000,18000) for _ in range(3)] if i else [0,0,0]
                normal=rng.choice(planes)[:3] if i%4 else rng.choice(((0,0,0),(0,16384,0),(16384,0,0)))
                cases.append((model,*velocity,*normal,rng.randrange(65536),rng.randrange(65536)))
            cmd=''.join(' '.join(map(str,q))+'\n' for q in cases)
            rows=subprocess.run([tmp/'probe',tmp/'steering.bin'],input=cmd,text=True,capture_output=True,check=True)
            for q,row in zip(cases,rows.stdout.splitlines(),strict=True):
                actual=list(map(int,row.split()))
                expected=reference(oracle,model,q[1:4],q[4:7],*q[7:]) if oracle else actual
                if actual!=expected:raise ValueError(f'{q}: native {actual}, original {expected}')
                digest.update((' '.join(map(str,[*q,*expected]))+'\n').encode())
            result={'route':slot,'inputs':len(cases),'sha256':digest.hexdigest()}
            if oracle:result['reference_ram_sha256']=oracle.image_hash
            results[str(model)]=result
            print(model,slot,len(cases),flush=True)
    if args.report:args.report.write_text(json.dumps(results,indent=2)+'\n')
    elif not args.retail_collection:
        ref=json.loads((ROOT/'verification/evidence/vehicle-collision.json').read_text())
        for v in ref.values():v.pop('reference_ram_sha256')
        if results!=ref:raise ValueError('Retail impact digest differs')


if __name__=='__main__':main()
