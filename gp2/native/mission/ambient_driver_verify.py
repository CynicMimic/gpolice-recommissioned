#!/usr/bin/env python3
"""Compare urban civilian road decisions with the PAL callback in live mission snapshots."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile

from disc_assets import MissionDisc
from catalog import catalog
from collision_verify import Retail
from pal_disc import DEFAULT_CUE
from steering_assets import export_steering, export_roads


def callbacks(o,region):
    get=lambda a:o.get(a,'<I')[0]
    byt=lambda a:o.get(a,'<B')[0]
    vec=lambda a:o.get(a,'<3i')
    addrs=[];node_rows=[]
    for bucket in range(64):
        n=get(0xffd68+4*bucket)
        while n:
            x,z,y=o.get(n+12,'<2hi')
            node_rows.append((x*16384,y,z*16384))
            addrs.append(get(n));n=get(n+4)
    ids={ptr:i for i,ptr in enumerate(addrs)}
    raw=bytes(o.cpu.mem_read(0,0x200000))
    gates=[];n=get(0xb3de0)
    while n:
        yaw=o.get(n+44,'<h')[0]
        gates.extend((*vec(n+4),*vec(n+48),((yaw+0x12000)//16384)%4,int(bool(get(n+92)))))
        n=get(n)
    yield 'G',[len(gates)//8,*gates],None
    for i,a in enumerate(addrs):
        o.cpu.mem_write(0,raw)
        if get(a)!=0x800ff058 or get(a+104)!=0x800c6c34:continue
        now=get(a+96);data=[]
        for j,p in enumerate(addrs):
            pose=get(p+44)
            o.call(0x80020054,pose,now,0x80001900)
            pos=vec(0x1900)
            rot=o.call(0x8002010c,pose,now)
            data.extend((j,get(p+168),ids.get(get(p+256),-1),*pos,*vec(pose+128),*node_rows[j],*o.get(rot+12,'<3h')))
            if i==j:position=pos
        yield 'P',[len(addrs),*data],None
        count=0;selected=0;sigrows=[]
        n=get(0xff024)
        while n:
            count+=1
            if n==get(a+244):selected=count
            sigrows.extend((count,*o.get(n+4,'<2h'),*o.get(n+20,'<i'),byt(n+16),*o.get(n+8,'<8B')))
            n=get(n)
        params=[get(a+156),region,*o.get(a+280,'<h'),*vec(get(a+44)+128),i,now,selected,byt(a+337),byt(a+338),byt(a+335),
                count,*sigrows,-1,-1,byt(a+334),get(a+184),*o.get(a+192,'<i'),get(a+168),get(a+172),*o.get(a+188,'<i'),
                *position,*vec(a+232),*vec(a+208)]
        o.put(0xffe78,0)
        o.call(0x800bcab8,a,a+232,0xffffffff,now)
        interval=o.get(a+160,'<i')[0]
        expected=[-1] if interval==-1 else [byt(a+334),get(a+184),*o.get(a+192,'<i'),get(a+168),interval,*vec(get(a+44)+128),*vec(a+208)]
        yield 'A',params,expected
    o.cpu.mem_write(0,raw)


def main():
    arg=argparse.ArgumentParser(description=__doc__);arg.add_argument('--cue',type=Path,default=Path(DEFAULT_CUE))
    arg.add_argument('--collection',type=Path,required=True);arg.add_argument('--story',type=int)
    arg.add_argument('--report',type=Path);args=arg.parse_args()
    src=Path(__file__).parent;disc=MissionDisc(args.cue)
    with tempfile.TemporaryDirectory() as temp:
        dest=Path(temp);exe=dest/'check';report={}
        subprocess.run(['c++','-O2','-std=c++17',*(src/(n+'.cpp') for n in ('tests/traffic_queries','steering_traffic','steering_road',
                        'steering','collision','collision_debris')),'-o',exe],check=True)
        export_steering(disc,dest)
        for m in catalog(disc):
            if not m.grid_id or (args.story and (m.category!='story' or args.story!=m.number)):continue
            name=f'{m.category}-{m.number:02}'
            export_roads(disc,dest,m);raw=disc.resource(m.group,m.grid_id)
            heads=struct.unpack_from('<'+'I'*struct.unpack_from('<H',raw,2)[0],raw,int.from_bytes(raw[4:8],'little'))
            rows=[];dig=hashlib.sha256()
            for state in ('hud','neutral','steer','pause','resume'):
                o=Retail(args.collection/name/(state+'.ram'))
                if not o.get(0xffe80,'<I')[0]:continue
                r=o.get(0x100cd0,'<I')[0];xz=o.get(r,'<2i')
                region=next(i for i,h in enumerate(heads) if tuple(max(0,n-131072) for n in struct.unpack_from('<2i',raw,h))==xz)
                rows.extend(callbacks(o,region))
            cmds=''.join(' '.join(map(str,[op,*par]))+'\n' for op,par,_ in rows)
            if rows and max(abs(int(v)) for op,params,expect in rows for v in params)>2147483647:
                raise ValueError((name,[(op,v) for op,params,ret in rows for v in params if v>2147483647][:8]))
            output=subprocess.check_output([exe,dest/'steering.bin'],input=cmds,text=True)
            count=bad=0;errors=[];families=[0,0]
            for line,(op,params,expected) in zip(output.splitlines(),(row for row in rows if row[2] is not None),strict=True):
                count+=1;families[params[0]]+=1
                actual=list(map(int,line.split()))
                if actual!=expected:
                    bad+=1
                    if len(errors)<6:errors.append((params[0],params[-17:],actual,expected))
                dig.update(line.encode()+b'\n')
            print(name,count,bad,errors[:3],flush=True)
            report[name]={'ground':families[0],'flying':families[1],'mismatches':bad,'examples':errors,'sha256':dig.hexdigest()}
        if args.report:args.report.write_text(json.dumps(report,indent=2)+'\n')
        if any(r['mismatches'] for r in report.values()):raise SystemExit(1)

if __name__=='__main__':main()
