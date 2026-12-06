#!/usr/bin/env python3
"""Compare the civilian vehicle spawner with original urban gameplay memory."""
import argparse
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile

from catalog import catalog
from collision_verify import Retail
from disc_assets import MissionDisc, ROOT
from ambient_traffic_assets import export_ambient
from pal_disc import DEFAULT_CUE
from steering_assets import export_steering, export_roads


def cases(o,region):
    get=lambda a:o.get(a,'<I')[0]
    nodes=[]
    for bucket in range(64):
        n=get(0xffd68+4*bucket)
        while n:
            x,z,y=o.get(n+12,'<2hi')
            nodes.append((x*16384,y,z*16384))
            n=get(n+4)
    yield 'B',[len(nodes),*(v for row in nodes for v in row)],None
    rng=random.Random(0x7964)
    eye=o.get(0x51a18,'<3i')
    nose=o.get(0x51a3c,'<3h')
    pointer=0x80001100
    o.put(0x500d4,0);o.put(0xffe78,0)
    player=get(0xb5260);o.put(player+8,get(player+8)|2)
    timer=get(0x40100)
    actors=[]
    for family in (0,1):
        head=0
        while True:
            data=o.cpu.mem_read(head,0x200000-head)
            offset=data.find(struct.pack('<I',0x800ff058))
            if offset<0:break
            head+=offset
            if head%4==0 and get(head+24)==17 and get(head+156)==family and get(head+44) and get(head+48):
                actors.append(head|0x80000000);break
            head+=1
    raw=bytes(o.cpu.mem_read(0,0x200000))
    for i in range(128):
        seed=rng.randrange(1<<32)
        pos=tuple(n+rng.randrange(-120000,120001) if j!=1 else n+rng.randrange(-8000,8001) for j,n in enumerate(eye))
        o.put(0x51a18,*pos);o.put(0x40868,seed);o.put(pointer,0,0,0)
        found=o.call(0x800c7964,pointer,timer)
        point=o.get(pointer,'<3i')
        yield 'F',[seed,region,*pos,*nose],[found,get(0x40868),*(point if found else ())]
        if not found or not actors:continue
        family=i%len(actors);actor=actors[family]
        o.put(0x40868,seed);roll=o.call(0x8001c79c,0,0)
        row=(roll//7)%(7 if family else 10)
        table=get(0xffe80)+(10 if family else 0)*12
        o.put(actor+152,get(table+12*row+4))
        o.call(0x800c80f4,actor,timer,row,pointer)
        motion=get(actor+44);draw=get(actor+48)
        result=[get(0x40868),(get(draw+40)-0x80040874)//4,*o.get(actor+334,'<B'),
                *o.get(actor+188,'<i'),get(actor+172),get(actor+160),*o.get(actor+196,'<3i'),
                *o.get(motion+128,'<3i'),*o.get(actor+232,'<3i')]
        yield 'P',[seed,region,timer,family,*point],result
        o.cpu.mem_write(0,raw)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--cue',type=Path,default=Path(DEFAULT_CUE))
    p.add_argument('--collection',type=Path,required=True)
    p.add_argument('--report',type=Path)
    p.add_argument('--story',type=int)
    args=p.parse_args()
    disc=MissionDisc(args.cue);src=Path(__file__).parent;results={}
    with tempfile.TemporaryDirectory() as temporary:
        dest=Path(temporary)
        sources=['tests/ambient_traffic.cpp','ambient_traffic.cpp','steering.cpp','steering_road.cpp',
                 'steering_traffic.cpp','collision.cpp','collision_debris.cpp']
        exe=dest/'check'
        subprocess.run(['c++','-O2','-std=c++17',*(src/name for name in sources),'-o',exe],check=True)
        export_steering(disc,dest)
        for m in catalog(disc):
            if not m.grid_id or (args.story and (m.category!='story' or m.number!=args.story)):continue
            name=f'{m.category}-{m.number:02}'
            o=Retail(args.collection/name/'hud.ram')
            if not o.get(0xffe80,'<I')[0]:continue
            export_ambient(disc,dest,m);export_roads(disc,dest,m)
            grid=disc.resource(m.group,m.grid_id)
            base=o.get(0x100cd0,'<I')[0]
            rx,rz,ceiling,w,h,exits,links=o.get(base,'<3i4B')

            regions=struct.unpack_from('<'+'I'*struct.unpack_from('<H',grid,2)[0],grid,int.from_bytes(grid[4:8],'little'))
            region=next(i for i,a in enumerate(regions) if tuple(max(0,n-131072) for n in struct.unpack_from('<2i',grid,a))==(rx,rz))
            rows=list(cases(o,region))
            commands=''.join(' '.join(map(str,[op,*params]))+'\n' for op,params,_ in rows)
            out=subprocess.check_output([exe,dest/'ambient-traffic.bin',dest/'steering.bin'],text=True,input=commands)
            failures=[];hit=0;n_place=0
            for line,(op,params,expect) in zip(out.splitlines(),(r for r in rows if r[2] is not None),strict=True):
                actual=list(map(int,line.split()))
                if actual!=expect and len(failures)<4:failures.append((op,params,actual,expect))
                if op=='F':hit+=expect[0]
                else:n_place+=1
            if failures:raise ValueError((name,failures))
            results[name]={'searches':128,'successful_positions':hit,'vehicle_constructions':n_place,
                           'reference_sha256':o.image_hash,'sha256':hashlib.sha256(out.encode()).hexdigest()}
            print(name,hit,n_place,flush=True)
    if args.report:args.report.write_text(json.dumps(results,indent=2)+'\n')

if __name__=='__main__':main()
