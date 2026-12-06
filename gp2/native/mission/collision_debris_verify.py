#!/usr/bin/env python3
"""Compare all 64 GP3DSP slot records after camera motion, plus the original random stream."""
import argparse
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile

from disc_assets import MissionDisc,ROOT
from catalog import catalog
from collision_assets import export_collision
from collision_verify import Retail
from pal_disc import DEFAULT_CUE
from steering_assets import export_steering


def original(oracle,seed,start,steps):
    oracle.put(0x500d4,0) # select external camera position
    oracle.put(0xb5998,0) # active display
    # Fresh private pool as at mission init, including untouched spare/angle words.
    oracle.cpu.mem_write(0xe9b48,bytes(64*44))
    oracle.call(0x800cd310)
    oracle.put(0x51a18,*start)
    oracle.call(0x800b6008,0,3)
    oracle.put(0x40868,seed)
    for camera,count in steps:
        oracle.put(0x51a18,*camera)
        oracle.call(0x800b622c,20000)
        result=[*oracle.get(0x40868,'<I'),oracle.call(0x80098a68,0x80051a18),*oracle.get(0xe6e48,'<3i')]
        for i in range(64):
            base=0xe9b48+i*44
            flags,=oracle.get(base+18,'<H')
            visible=int(bool(flags&1) and i<count)
            if visible:
                oracle.cpu.reg_write(oracle.regs.UC_MIPS_REG_SP,0x801ffa00)
                oracle.cpu.reg_write(oracle.regs.UC_MIPS_REG_S0,base|0x80000000)
                oracle.cpu.emu_start(0x800cfb40,0x800cfba0,count=3000)
            matrix=list(oracle.get(base,'<9h'))
            result.extend(oracle.get(base+20,'<3i'))
            result.extend(matrix)
            tint,roll,pitch=oracle.get(base+36,'<3H')
            compound,=oracle.get(base+32,'<I')
            shape,=oracle.get(compound+8,'<I')
            result.extend((flags,pitch,roll,tint,(shape-0x80040874)//4,visible))
        active=0
        for i in range(64):
            base=0xe9b48+i*44
            p=oracle.get(base+20,'<3i')
            if not oracle.get(base+18,'<H')[0] or any(abs(x)>7900000 for x in p):continue
            compound,=oracle.get(base+32,'<I')
            handle,=oracle.get(compound+8,'<I')
            shape,=oracle.get(handle,'<I')
            bounds=oracle.get(shape+28,'<6h')
            raw_radius=max(*bounds[3:],*(-n for n in bounds[:3]))
            r=((((raw_radius>>1)*0x376d & 0x7fffffff)>>12)*oracle.get(shape+2,'<H')[0])>>8
            x,y,z=p
            result.append(i)
            result.extend(oracle.query('b',[0x7fffffff,x-r,y-1000,z-1000,x+r,y+1000,z+1000]))
            a,b=(x-r-3000,y,z),(x+r+3000,y,z)
            result.extend(oracle.query('v',[0x7fffffff,*a,*b]))
            result.extend(oracle.query('s',[0x7fffffff,*(q*256 for q in a),12000,0,0,12000,128000,256000,128000,0]))
            active+=1
            if active==3:break
        result.append(active)
        yield result


def main():
    arg=argparse.ArgumentParser(description=__doc__)
    arg.add_argument('--cue',type=Path,default=Path(DEFAULT_CUE))
    arg.add_argument('--retail-collection',type=Path)
    arg.add_argument('--report',type=Path)
    args=arg.parse_args()
    if args.report and not args.retail_collection:arg.error('--report requires --retail-collection')
    disc=MissionDisc(args.cue)
    rng=random.Random(111901)
    results={}
    with tempfile.TemporaryDirectory() as temp:
        tmp=Path(temp);src=Path(__file__).parent
        export_steering(disc,tmp)
        subprocess.run(['c++','-std=c++17','-O2',src/'tests/collision_debris.cpp',src/'collision.cpp',
                        src/'collision_debris.cpp',src/'steering.cpp',src/'steering_road.cpp',src/'steering_traffic.cpp','-o',tmp/'check'],check=True)
        for m in catalog(disc):
            if m.grid_id:continue
            name=f'{m.category}-{m.number:02}'
            oracle=Retail(args.retail_collection/name/'neutral.ram') if args.retail_collection else None
            geometry=disc.resource(m.group,8727)
            base=struct.unpack_from('<I',geometry,8)[0]
            start=struct.unpack_from('<3i',geometry,base+4)
            seed=rng.randrange(1<<32)
            steps=[];camera=list(start)
            for i in range(45):
                if i%5==0:camera[rng.randrange(3)]+=rng.choice((-1,1))*rng.randint(800000,1800000)
                elif i%13==0:camera[:]=[rng.randint(-4000000,4000000) for _ in camera]
                else:camera[:]=[q+rng.randrange(-240000,240000) for q in camera]
                steps.append((tuple(camera),rng.choice((0,12,30,50,64))))
            cmd=' '.join(map(str,[seed,*start]))+'\n'+''.join(' '.join(map(str,[*c,k]))+'\n' for c,k in steps)
            export_collision(disc,m.group,None,tmp/'collision.bin')
            exe=subprocess.run([tmp/'check',tmp/'collision.bin',tmp/'steering.bin'],input=cmd,text=True,capture_output=True,check=True)
            digest=hashlib.sha256();queries=0;reference=original(oracle,seed,start,steps) if oracle else None
            for i,line in enumerate(exe.stdout.splitlines()):
                v=list(map(int,line.split()))
                expected=next(reference) if reference else v
                if v!=expected:
                    col=next(j for j,(a,b) in enumerate(zip(v,expected)) if a!=b)
                    raise ValueError(f'{name} step {i} column {col} native {v[col]} original {expected[col]}')
                digest.update((line+'\n').encode())
                queries+=3*v[-1]
            result={'steps':len(steps),'slot_records':64*len(steps),'physical_queries':queries,'sha256':digest.hexdigest()}
            if oracle:result['reference_ram_sha256']=oracle.image_hash
            results[name]=result
            print(name,len(steps),flush=True)
    if args.report:args.report.write_text(json.dumps(results,indent=2)+'\n')
    elif not args.retail_collection:
        ref=json.loads((ROOT/'verification/evidence/debris-collision.json').read_text())
        for r in ref.values():r.pop('reference_ram_sha256')
        if results!=ref:raise ValueError('Debris field differs from retail result')


if __name__=='__main__':main()
