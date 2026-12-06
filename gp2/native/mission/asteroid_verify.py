#!/usr/bin/env python3
"""Compare native AsterAI primary and directional constructors against the PAL executable."""
import argparse
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from catalog import catalog
from disc_assets import MissionDisc,ROOT
from collision_verify import Retail
from pal_disc import DEFAULT_CUE
from steering_assets import export_steering
from collision_assets import export_collision

def spawn_case(o,seed,count,active,position,velocity,drift,basis):
    initial=o.cpu.mem_read(0,0x200000)
    get=lambda a:o.get(a,'<I')[0]
    time=get(0x40100);player=get(0xb2ef8);movement=get(player+44)
    o.cpu.mem_write(player+0x170&0x1fffff,struct.pack('<h',active))
    o.cpu.mem_write(0x1800,struct.pack('<9h',*basis))
    o.call(0x8002053c,movement,0x80001800)
    o.put(0x1800,*position);o.call(0x800205a8,movement,0x80001800,time)
    o.put(0x1800,*velocity);o.call(0x80020628,movement,0x80001800)
    o.put(0xe61f0,*drift);o.put(0xe5d28,0);o.put(0xe5d18,0)
    o.put(0x40868,seed)
    head=get(0x51814)
    def record(actor):
        motion,draw,collider=o.get(actor+44,'<3I')
        fx=get(actor+112)
        shape=(get(draw+40)-0x80040874)//4
        angles=o.get(fx+0xd4,'<6h')
        o.call(0x80020054,motion,time,0x80001900)
        matrix=o.call(0x8002010c,motion,time)
        return [shape,get(collider+52)//256,*o.get(draw+0x8e,'<H'),*o.get(draw+0x8a,'<H'),
               get(actor+96)-time,get(actor+120),*o.get(0x1900,'<3i'),
               *o.get(motion+128,'<3i'),*o.get(matrix,'<9h'),*angles[::2],*angles[1::2]]
    for i in range(count+1):
        topup=i==count
        o.put(0xe5cf0,count+int(topup))
        actor=o.call(0x800b6c2c,head,time,0x20 if topup else 0,0 if topup else i)
        if not actor:raise ValueError('Retail actor pool exhausted')
        if i==0:first=actor
        yield record(actor)
    yield [get(0x40868)]
    o.call(0x800b8918,first,player,time,0)
    yield list(o.get(movement+128,'<3i'))
    # The PAL callback reads weapon class and damage from the contacting object.
    o.put(0x1100+0x34,0x80002000);o.put(0x1100+0x1c,2);o.put(0x2000+24,1)
    o.cpu.mem_write(0x2076,struct.pack('<hB',1001,0))
    o.put(0xe5d08,0)
    spawned=[]
    from unicorn import UC_HOOK_CODE
    def capture(cpu,at,size,_):
        spawned.append(cpu.reg_read(o.regs.UC_MIPS_REG_V0))
    def skip(cpu,at,size,_):cpu.reg_write(o.regs.UC_MIPS_REG_PC,cpu.reg_read(o.regs.UC_MIPS_REG_RA))
    hooks=[o.cpu.hook_add(UC_HOOK_CODE,skip,begin=at,end=at) for at in (0x80015d88,0x80028744)]
    hooks.append(o.cpu.hook_add(UC_HOOK_CODE,capture,begin=0x800b6cec,end=0x800b6cec))
    o.cpu.ctl_remove_cache(0x800b6c2c,0x800b6cfc)
    o.call(0x800b80d0,first,0x80001100,time)
    for hook in hooks:o.cpu.hook_del(hook)
    if not spawned:raise RuntimeError("Original fracture emitted no actors")
    yield [count+len(spawned)]
    for actor in spawned:yield record(actor)
    yield [get(0x40868)]
    o.cpu.mem_write(0,bytes(initial))
    o.cpu.mem_write(player+0x170&0x1fffff,struct.pack('<h',active))
    o.cpu.mem_write(0x1800,struct.pack('<9h',*basis))
    o.call(0x8002053c,movement,0x80001800)
    o.put(0x1800,*position);o.call(0x800205a8,movement,0x80001800,time)
    o.put(0x1800,*velocity);o.call(0x80020628,movement,0x80001800)
    o.put(0xe61f0,*drift);o.put(0xe5d28,0);o.put(0xe5d18,0);o.put(0xe5cf0,1);o.put(0x40868,seed)
    actor=o.call(0x800b6c2c,head,time,0,0)
    # The fixture calls callbacks itself. Skip only registration into the separate live scheduler.
    timer_hook=o.cpu.hook_add(UC_HOOK_CODE,skip,begin=0x80026448,end=0x80026448)
    o.cpu.ctl_remove_cache(0x80026448,0x80026480)
    for dt in (1000,3500):
        pos=(position[0]+900000*(dt==3500),*position[1:])
        # Set the independent player pose at this callback timestamp.
        # The asteroid's own transform and timed controller execute normally.
        o.put(movement+72,time+dt,*pos,*(n*256 for n in pos))
        o.put(movement+112,time+dt,*(n*256 for n in pos))
        o.call(0x800b8b7c,actor,0,time+dt)
        obj=get(actor+44)
        o.call(0x80020054,obj,time+dt,0x80001900)
        yield [get(actor+96)-time,get(0x40868),*o.get(0x1900,'<3i'),*o.get(obj+128,'<3i')]
    o.cpu.hook_del(timer_hook)
    o.cpu.ctl_remove_cache(0x80026448,0x80026480)
    o.cpu.mem_write(0,bytes(initial))

def live_visibility(exe,directory,collection,name):
    checked=visible=0
    digest=hashlib.sha256()
    for moment in ('hud','neutral','steer','pause','resume'):
        raw=(collection/name/(moment+'.ram')).read_bytes()
        def get(address,fmt):return struct.unpack_from('<'+fmt,raw,address&0x1fffff)
        camera=get(0xeed98,'I')[0]
        basis=get(camera,'9h');eye=get(camera+24,'3i')
        projection=get(0xeecb8,'9h')
        config=[*eye,*(basis[3*j+i] for i in range(3) for j in range(3)),*projection,
                *get(0xecac0,'h'),*get(0xf1390,'i')]
        rows=[];expected=[];address=0
        while (address:=raw.find(bytes.fromhex('f45c0e80'),address+1))>=0:
            if address%4 or get(address+24,'I')[0]!=14:continue
            obj=get(address+64,'I')[0];draw=get(address+48,'I')[0]
            model=get(get(draw+40,'I')[0],'I')[0]
            rows.append([*config,*get(get(obj+44,'I')[0],'3i'),*get(obj+64,'i'),*get(model+2,'H')])
            expected.append(int(bool(get(obj+60,'I')[0]&256)))
        lines=''.join(' '.join(map(str,row))+'\n' for row in rows)
        actual=list(map(int,subprocess.check_output([exe,directory/'collision.bin'],input=lines,text=True).split()))
        if actual!=expected:raise ValueError(f'Live drawable visibility differs at {name} {moment}')
        checked+=len(expected);visible+=sum(expected);digest.update(bytes(actual))
    return {'records':checked,'visible':visible,'sha256':digest.hexdigest()}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--cue',type=Path,default=Path(DEFAULT_CUE));p.add_argument('--retail-collection',type=Path)
    p.add_argument('--report',type=Path)
    args=p.parse_args()
    if args.report and not args.retail_collection:p.error('--report requires --retail-collection')
    disc=MissionDisc(args.cue);rng=random.Random(169042);results={}
    with tempfile.TemporaryDirectory() as root:
        d=Path(root);src=Path(__file__).parent
        export_steering(disc,d)
        subprocess.run(['c++','-std=c++17','-O2',src/'tests/asteroid.cpp',src/'asteroid.cpp',
                        src/'steering.cpp',src/'steering_road.cpp',src/'steering_traffic.cpp',src/'collision.cpp',src/'collision_debris.cpp','-o',d/'test'],check=True)
        visibility_exe=d/'visibility'
        sources=[src/'asteroid.cpp',src/'steering.cpp',src/'steering_road.cpp',src/'steering_traffic.cpp',src/'collision.cpp',src/'collision_debris.cpp']
        subprocess.run(['c++','-std=c++17','-O2',src/'tests/asteroid_visibility.cpp',*sources,'-o',visibility_exe],check=True)
        for m in catalog(disc):
            if m.grid_id:continue
            name=f'{m.category}-{m.number:02}'
            o=Retail(args.retail_collection/name/'neutral.ram') if args.retail_collection else None
            digest=hashlib.sha256();n=0;fractures=0;fragment_rows=0
            for i in range(32):
                count=1+i%4;seed=rng.randrange(1<<32);active=i%2
                pos=[rng.randrange(-3000000,3000000) for _ in range(3)]
                velocity=[rng.randrange(-8000,8000) for _ in range(3)]
                drift=[rng.randrange(-6000,6000) for _ in range(3)]
                basis=(0,0,-16384,0,16384,0,16384,0,0) if i%3 else (16384,0,0,0,16384,0,0,0,16384)
                params=(seed,count,active,pos,velocity,drift,basis)
                cmd=' '.join(map(str,[seed,count,active,*pos,*velocity,*drift,*basis]))+'\n'
                lines=subprocess.check_output([d/'test',d/'steering.bin'],input=cmd,text=True).splitlines()
                actual=[list(map(int,row.split())) for row in lines]
                if o:
                    for j,(a,b) in enumerate(zip(actual,spawn_case(o,*params),strict=True)):
                        if a!=b:raise ValueError(f'{name} case {i}, output {j}: native {a}, retail {b}')
                digest.update((str(actual)+'\n').encode());n+=count+1
                fractures+=1;fragment_rows+=actual[count+3][0]-count-1
            result={'primary_and_topup':n,'hull_contacts':fractures,'primary_destructions':fractures,'fragments':fragment_rows,'replacements':fractures,'controller_callbacks':fractures*2,'sha256':digest.hexdigest()}
            if o:
                result['reference_ram_sha256']=o.image_hash
                export_collision(disc,m.group,None,d/'collision.bin')
                result['live_visibility']=live_visibility(visibility_exe,d,args.retail_collection,name)
            results[name]=result
            print(name,n,flush=True)
    if args.report:args.report.write_text(json.dumps(results,indent=2)+'\n')
    elif not args.retail_collection:
        ref=json.loads((ROOT/'verification/evidence/asteroids.json').read_text())
        for r in ref.values():
            r.pop('reference_ram_sha256');r.pop('live_visibility')
        if results!=ref:raise ValueError('AsterAI digest differs')

if __name__=='__main__':main()
