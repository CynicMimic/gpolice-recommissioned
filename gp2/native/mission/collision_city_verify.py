#!/usr/bin/env python3
"""Compare collision queries and directed gate commands across the 37 PAL cities."""
import argparse
import json
from pathlib import Path
import random
import struct
import tempfile

from disc_assets import MissionDisc,ROOT
from catalog import catalog
from collision_assets import sector_data
from collision_verify import build_probe,compare,Retail
from pal_disc import DEFAULT_CUE


def cases(disc,mission,regions,gates,rng):
    # Urban Race's first Appear/Kill sequence has already replaced these two
    # placements in the original comparison checkpoint. Replay its actual MOB operands.
    if mission.category=='bonus' and mission.number==2:
        script=disc.resource(mission.group,mission.script_id)
        record=struct.unpack_from('<I',script,8)[0]
        while record:
            next_record,actor=struct.unpack_from('<Ii',script,record)
            if actor in (65,66):
                model=struct.unpack_from('<I',script,record+12)[0]
                yield 'r',[0,model,*struct.unpack_from('<3i',script,record+28)]
            record=next_record

    yield 'g',[-1,-1,1]
    yield 'g',[-1,-1,0]
    for src,dest,ordinal,x,y,z,yaw,ceiling,upper,dest_yaw,width in gates:
        quad=((yaw+8192)>>14)&3
        axis=0 if quad&1 else 2
        center=[x,y+10240,z]
        center[axis]+=229376 if quad<2 else -229376
        half=[width*32768,30480,width*32768]
        half[axis]=65536
        for opened in (1,0):
            yield 'g',[src,dest,opened]
            yield 'x',[src,*center]
            for k in range(3):
                for delta in (half[k],half[k]+1,-half[k],-half[k]-1):
                    pos=center.copy();pos[k]+=delta
                    yield 'x',[src,*pos]
    for i in range(240):
        region=rng.randrange(len(regions))
        body=rng.choice(regions[region])
        if gates and i%14==0:
            src,dest,ordinal,x,y,z,yaw,ceiling,upper,_,width=rng.choice(gates)
            yield 'g',[src,dest,(i//14)%2]
            if upper>=0:
                region=src
                body=regions[src][upper+(i//14)%2]
        center=body[1:4]
        half=[rng.randint(400,22000) for _ in center]
        start=[c-r for c,r in zip(center,half)]
        end=[c+r for c,r in zip(center,half)]
        if i%4<2:yield 'b',[region,*start,*end]
        elif i%4==2:
            # Sight uses Q8 signed start and destination internally.
            if max(start+end)<8388608:yield 'v',[region,*start,*end]
        elif max(start)<8388608:
            velocity=[rng.randint(-12000,12000) for _ in center]
            yield 's',[region,*(q*256 for q in start),*velocity,rng.randint(1,3200),
                       128000,256000,128000,(i//4)%2]


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cue',type=Path,default=Path(DEFAULT_CUE))
    parser.add_argument('--retail-collection',type=Path)
    parser.add_argument('--report',type=Path)
    args=parser.parse_args()
    if args.report and not args.retail_collection:parser.error('--report requires --retail-collection')
    disc=MissionDisc(args.cue)
    result={}
    rng=random.Random(2210)
    with tempfile.TemporaryDirectory() as tmp:
        exe=Path(tmp)/'query'
        build_probe(exe)
        for mission in catalog(disc):
            if mission.grid_id is None:continue
            name=f'{mission.category}-{mission.number:02}'
            gates=[]
            regions,planes=sector_data(disc,mission.group,mission.grid_id,gates)
            oracle=Retail(args.retail_collection/name/'neutral.ram') if args.retail_collection else None
            if oracle:oracle.reset_gate_fixture()
            result[name]=compare(disc,mission.group,mission.grid_id,regions,planes,
                                 list(cases(disc,mission,regions,gates,rng)),oracle,exe)
            print(name,result[name]['counts'],flush=True)
    if args.report:args.report.write_text(json.dumps(result,indent=2)+'\n')
    elif not args.retail_collection:
        ref=json.loads((ROOT/'verification/evidence/campaign-collision.json').read_text())
        for r in ref.values():r.pop('reference_ram_sha256')
        if ref!=result:raise ValueError('Original city digest differs')


if __name__=='__main__':main()
