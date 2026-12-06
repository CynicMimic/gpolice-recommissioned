#!/usr/bin/env python3
"""Check fixed orbital geometry against independent retail GP3DSP query digests."""
import argparse
import json
from pathlib import Path
import random

from catalog import catalog
from collision_assets import orbital_data
from collision_verify import compare, Retail
from disc_assets import MissionDisc, ROOT
from pal_disc import DEFAULT_CUE


def queries(regions, rng):
    for i in range(600):
        region=rng.randrange(len(regions))
        if regions[region]:
            volume=rng.choice(regions[region])
            center,radius=volume[1:4],volume[4:7]
        else:
            center,radius=(0,0,0),(220000,220000,220000)
        start=[c+rng.randint(-r-100,r+100) for c,r in zip(center,radius)]
        end=[q+rng.randint(-40000,40000) for q in start]
        if i%3==0:
            yield 'b',[region,*map(min,zip(start,end)),*map(max,zip(start,end))]
        elif i%3==1:
            yield 'v',[region,*start,*end]
        else:
            velocity=[rng.randint(-12000,12000) for _ in range(3)]
            yield 's',[region,*(q*256 for q in start),*velocity,rng.randint(1,3800),128000,256000,128000,i%2]


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cue',type=Path,default=Path(DEFAULT_CUE))
    parser.add_argument('--retail-collection',type=Path,help='Root with private original story-25/neutral.ram etc.')
    parser.add_argument('--report',type=Path)
    args=parser.parse_args()
    if args.report and not args.retail_collection:parser.error('--report requires --retail-collection')
    disc=MissionDisc(args.cue)
    rng=random.Random(9874)
    result={}
    for mission in catalog(disc):
        if mission.grid_id:continue
        name=f'{mission.category}-{mission.number:02}'
        regions,planes=orbital_data(disc,mission.group)
        retail=Retail(args.retail_collection/name/'neutral.ram') if args.retail_collection else None
        result[name]=compare(disc,mission.group,None,regions,planes,list(queries(regions,rng)),retail)
        print(name, result[name]['counts'],flush=True)
    if args.report:args.report.write_text(json.dumps(result,indent=2)+'\n')
    elif not args.retail_collection:
        ref=json.loads((ROOT/'verification/evidence/orbital-collision.json').read_text())
        for name,actual in result.items():
            expected=ref[name].copy()
            expected.pop('reference_ram_sha256')
            if actual!=expected:raise ValueError(name+' original digest differs')
        if set(result)!=set(ref):raise ValueError('Original orbital route set differs')


if __name__=='__main__':main()
