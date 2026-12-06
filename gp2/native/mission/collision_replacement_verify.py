#!/usr/bin/env python3
"""Compare GP3DGR class-6 shape substitution with the native city queries."""
import argparse
from collections import Counter
import json
from pathlib import Path
import tempfile

from catalog import catalog
from collision_assets import authored_substitutions, sector_data
from collision_verify import Retail, build_probe, compare
from disc_assets import MissionDisc, ROOT
from pal_disc import DEFAULT_CUE


def exercise(region,body):
    center=list(body[1:4])
    half=[abs(v) for v in body[4:7]]
    for axis in range(3):
        start=center.copy()
        end=center.copy()
        start[axis]-=half[axis]+2048
        end[axis]+=half[axis]+2048
        yield 'b',[region,*(v-16 for v in start),*(v+16 for v in end)]
        yield 'v',[region,*start,*end]
        velocity=[0,0,0]
        velocity[axis]=256*64
        ticks=(end[axis]-start[axis])//64+1
        yield 's',[region,*(v*256 for v in start),*velocity,ticks,128000,256000,128000,0]
        for d in (-1,1):
            p=center.copy()
            p[axis]+=d*half[axis]
            yield 'b',[region,*(v-5 for v in p),*(v+5 for v in p)]


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cue',type=Path,default=Path(DEFAULT_CUE))
    parser.add_argument('--retail-collection',type=Path)
    parser.add_argument('--report',type=Path)
    args=parser.parse_args()
    if args.report and not args.retail_collection:parser.error('--report needs --retail-collection')
    disc=MissionDisc(args.cue)
    report={}
    with tempfile.TemporaryDirectory() as directory:
        exe=Path(directory)/'collision-query'
        build_probe(exe)
        for mission in catalog(disc):
            if mission.grid_id is None:continue
            changes=list(authored_substitutions(disc,mission.group,include_partition=True))
            if not changes:continue
            name=f'{mission.category}-{mission.number:02}'
            templates=[]
            regions,planes=sector_data(disc,mission.group,mission.grid_id,None,templates)
            entries=[(i,b) for i,region in enumerate(regions) for b in region if b[0]]
            cases=[]
            counts=Counter()
            for old,new,x,y,z,mode in changes:
                if old==5518:
                    counts['actor_only_source']+=1
                    continue
                # The PAL actor registers its own key and coarse/medium template
                # flag, even if its model or partition differs from the scene body.
                near=((max(abs(x-body[1]),abs(z-body[3])),body[-1]!=mode,i,body)
                      for i,body in entries)
                nearest=min(near,default=None)
                if nearest is None or nearest[0]>=256:
                    counts['no_nearby_static_shape']+=1
                    continue
                _,different_partition,region,body=nearest
                if different_partition:counts['different_partition']+=1
                matching=body[1]>>7==x>>7 and body[3]>>7==z>>7
                counts['nonzero' if new else 'removal']+=1
                if not matching:counts['different_registration_key']+=1
                cases.extend(exercise(region,body))
                cases.append(('p',[region,old,new,mode,x,y,z]))
                cases.extend(exercise(region,body))
                if new:
                    # Original 800e0ce4 returns the earliest registered key.
                    cases.append(('p',[region,old,0,mode,x,y,z]))
                    cases.extend(exercise(region,body))
                for r,i,o,n,dy,ex,ey,ez,_,_ in templates:
                    if r==region and o==old and n==new and regions[r][i] is body:
                        changed=(new,body[1],body[2]+dy,body[3],ex,ey,ez)
                        cases.extend(exercise(r,changed))
            if not cases:continue
            oracle=Retail(args.retail_collection/name/'hud.ram') if args.retail_collection else None
            if oracle:
                # Compare mutations against an empty original replacement table.
                # Some bonus checkpoints have already registered scripted removals.
                oracle.put(0x80102de8,0)
                oracle.reset_gate_fixture()
            result=compare(disc,mission.group,mission.grid_id,regions,planes,cases,oracle,exe)
            result['placements']=dict(counts)
            report[name]=result
            print(name,result['counts'],counts,flush=True)
    if args.report:args.report.write_text(json.dumps(report,indent=2)+'\n')
    elif not args.retail_collection:
        reference=json.loads((ROOT/'verification/evidence/replacement-collision.json').read_text())
        for row in reference.values():row.pop('reference_ram_sha256')
        if reference!=report:raise ValueError('Original class-6 replacement digest differs')


if __name__=='__main__':main()
