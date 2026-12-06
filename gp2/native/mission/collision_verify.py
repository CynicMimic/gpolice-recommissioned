#!/usr/bin/env python3
"""Differential against PAL physics executed on a private, original 2 MiB gameplay RAM snapshot."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import random
import struct
import subprocess
import tempfile

from disc_assets import MissionDisc, ROOT
from collision_assets import sector_data, export_collision
from pal_disc import DEFAULT_CUE

MISS = 0x7fffff01
SCRATCH = 0x1f800000
REFERENCE = ROOT/"verification/evidence/urban-collision.json"


class Retail:
    def __init__(self, path):
        from unicorn import Uc, UC_ARCH_MIPS, UC_MODE_MIPS32, UC_MODE_LITTLE_ENDIAN
        from unicorn import mips_const as registers
        self.regs = registers
        raw = path.read_bytes()
        if len(raw)!=0x200000:
            raise ValueError("Expected an original 2 MiB PAL gameplay RAM dump")
        self.space=struct.unpack_from("<I",raw,0x51778)[0]!=0
        self.image_hash = hashlib.sha256(raw).hexdigest()
        self.cpu=Uc(UC_ARCH_MIPS,UC_MODE_MIPS32|UC_MODE_LITTLE_ENDIAN)
        self.cpu.mem_map(0,len(raw))
        self.cpu.mem_write(0,raw)
        self.cpu.mem_map(SCRATCH,4096)

    def put(self, address, *values):
        self.cpu.mem_write(address&0x1fffffff,struct.pack(f"<{len(values)}I",*(v&0xffffffff for v in values)))

    def get(self, address, fmt):
        return struct.unpack(fmt,self.cpu.mem_read(address&0x1fffffff,struct.calcsize(fmt)))

    def call(self, address, *args):
        r=self.regs
        for reg,value in zip((r.UC_MIPS_REG_A0,r.UC_MIPS_REG_A1,r.UC_MIPS_REG_A2,r.UC_MIPS_REG_A3),args):
            self.cpu.reg_write(reg,value)
        self.cpu.reg_write(r.UC_MIPS_REG_SP,0x801ffa00)
        self.cpu.reg_write(r.UC_MIPS_REG_RA,0x80001004)
        self.cpu.emu_start(address,0x80001004,count=800000)
        if self.cpu.reg_read(r.UC_MIPS_REG_PC)!=0x80001004:
            raise ValueError(f"PAL query 0x{address:x} did not return")
        return self.cpu.reg_read(r.UC_MIPS_REG_V0)

    def gate_rows(self):
        address=self.get(0xb3de0,'<I')[0]
        rows=[]
        while address:
            source,ordinal=self.get(address+40,'<2h')
            destination=self.get(address+72,'<i')[0]
            actor=self.get(address+104,'<I')[0]
            rows.append((source,ordinal,destination,address,actor))
            address=self.get(address,'<I')[0]
        return sorted(rows)

    def reset_gate_fixture(self):
        # Every directed door starts closed with no traffic. The comparisons
        # below then run the original commands, independent of opening traffic.
        self.put(0x100cd0,0) # skip refreshing the GPU's visible gate geometry
        self.put(0x104f38,-1) # invalidate original cached region boundary
        for source,i,_,gate,actor in self.gate_rows():
            self.put(gate+100,0) # no queued NPC transitions in this player fixture
            self.put(gate+92,0)
            self.put(actor+120,0)
            self.call(0x800f1588,i,source,0)
            self.call(0x800f1588,i,source,2)

    def query(self, op, args):
        region,*v=args
        if op=='x':
            # Keep the source's list traversal, hull inequalities, open flag and
            # player's actual region write. Bypass rendering and separate VM event delivery.
            if not hasattr(self,'travel_hooks'):
                from unicorn import UC_HOOK_CODE
                def skip(cpu,address,size,user_data):
                    cpu.reg_write(self.regs.UC_MIPS_REG_PC,cpu.reg_read(self.regs.UC_MIPS_REG_RA))
                self.travel_hooks=[self.cpu.hook_add(UC_HOOK_CODE,skip,begin=at,end=at)
                                   for at in (0x800d3e14,0x800a135c)]
            player=self.get(0xb5ab0,'<I')[0]
            env=self.get(player+56,'<I')[0]
            transform=self.get(player+44,'<I')[0]
            self.put(env+40,region)
            self.put(player+572,region) if self.get(0x51780,'<I')[0]==0x3ed else None
            self.put(transform+72,20000,*v)
            self.call(0x80098e54,20000)
            return list(self.get(env+40,'<i'))
        if op=='p':
            source,replacement,cell_kind,*position=v
            handle=lambda i:0x80040874+4*i if i else 0
            self.put(0x1100,*position)
            self.put(0x801ffa10,cell_kind,region)
            self.call(0x800e11b4,0x80001100,handle(source),handle(replacement),0)
            self.put(0x1100,*position)
            return [int(self.call(0x800e0ce4,0x80001100,0x80001180)!=0)]
        if op=='r':
            self.put(0x1100,*v[1:])
            self.put(0x1180,0xffffffff)
            found=self.call(0x800e0ce4,0x80001100,0x80001180)
            return [int(found!=0 and self.get(0x1180,'<I')[0]==0)]
        if op=='g':
            destination,opened=v
            if region<0:self.call(0x8009a0a8,opened)
            else:self.call(0x80099ff0,region,destination,opened)
            result=[]
            grid=self.get(0x100cd8,'<I')[0]
            table=self.get(grid+4,'<I')[0]
            for source,i,dest,gate,actor in self.gate_rows():
                region_record=self.get(table+4*source,'<I')[0]
                y=self.get(region_record+32+16*i,'<i')[0]
                result.extend((source,i,dest,self.get(gate+92,'<i')[0],y))
                result.extend(self.get(gate+28,'<3i'))
                physical=self.get(actor+52,'<I')[0]
                result.extend(q>>8 for q in self.get(physical+52,'<3i'))
            return [len(result)//11,*result]
        if op=='v':
            self.put(0x1100,*v[:3]);self.put(0x1180,*v[3:])
            return [self.call(0x80024d58,region,0x80001100,0x80001180)]
        if op=='s':
            start,velocity,ticks,half,ignore=v[:3],v[3:6],v[6],v[7:10],v[10]
            self.put(SCRATCH,0,ticks,ignore,region,int(any(velocity)),*start,0,0,0,*half,*velocity)
            self.call(0x80025520,SCRATCH)
            self.call(0x8002504c,SCRATCH)
            tick=self.get(SCRATCH+200,'<i')[0]
            if tick==MISS:return [MISS,0,0,0,0]
            return [tick,*self.get(SCRATCH+196,'<i'),*self.get(SCRATCH+204,'<3h')]
        if op=='b':
            self.put(0x1100,*v)
            self.call(0x800d3b50 if self.space else 0x800e1f2c,region,0x80001100,0x80001200)
            address=self.get(0x1200,'<I')[0]
            out=[]
            while address:
                shape,*values,after=self.get(address,'<I3i4x3iI')
                rid=(shape-0x80040874)//4 if shape else 0
                out.extend([rid,*values])
                # The query lent its boundary records to its caller after
                # dividing them by 256. The narrow-phase consumer restores them.
                if not self.space and 0x80104f40<=address<0x80105368:
                    self.call(0x80025768,SCRATCH,address)
                address=after
            return [len(out)//7,*out]
        if op=='i':
            sp=0x801ffa00
            self.cpu.reg_write(self.regs.UC_MIPS_REG_SP,sp)
            self.cpu.reg_write(self.regs.UC_MIPS_REG_S0,sp+0x28)
            self.cpu.reg_write(self.regs.UC_MIPS_REG_S5,0x80001100)
            self.put(sp+0x28,*v[:3])
            self.cpu.mem_write(0x110c,struct.pack("<3h",*v[3:]))
            # The intervening fragment spawns visual effects, plays sounds and
            # debits health; it does not write the three projected components.
            self.cpu.emu_start(0x8010e4ec,0x8010e578,count=600)
            self.cpu.emu_start(0x8010e8c4,0x8010e940,count=600)
            return list(self.get(sp+0x28,'<3i'))
        if op=='a':
            d,speed,half,touch=v[:3],v[3:6],v[6:9],v[9]
            flags=10 if touch else 9
            # Two actors already in the current prediction interval. The
            # original scheduler can otherwise request a distant broad recheck.
            for actor in (0x80004000,0x80004200):
                self.put(actor+0x4c,10000000,10000000,10000000)
                self.put(actor+0x70,100000)
            self.put(0x1300,flags,0)
            self.put(SCRATCH,0,0x80004000,0x80004200,0,0,0x80001300,*half,*d,
                     *map(abs,d),*speed,*(abs(q)-h for q,h in zip(d,half)))
            self.call(0x800287fc if touch else 0x80028774,SCRATCH)
            return list(self.get(0x1304,'<i'))
        raise ValueError(op)


def cases(regions,planes):
    rng=random.Random(992021)
    for i in range(1800):
        _,x,y,z,ex,ey,ez,*_=rng.choice(regions[0])
        if min(ex,ey,ez)<0:continue
        if i%5:
            x+=rng.randint(-ex-2000,ex+2000); y+=rng.randint(-ey-2000,ey+2000)
            z+=rng.randint(-ez-2000,ez+2000)
        a=x,y,z
        if i%3:
            velocity=[rng.randint(-12000,12000) for _ in range(3)]
            ticks=rng.randint(1,3500);half=rng.choice(((500,1000,500),(1,1,1)))
            origin=[q*256+rng.randint(0,255) for q in a]
            yield 's',[0,*origin,*velocity,ticks,*(q*256 for q in half),rng.randrange(2)]
        else:
            yield 'v',[0,*a,*(q+rng.randint(-125000,125000) for q in a)]
    for i in range(600):
        b=rng.choice(regions[0])
        half=[rng.randint(3000,28000),rng.randint(3000,40000),rng.randint(3000,28000)]
        lo=[c-h for c,h in zip(b[1:4],half)]
        hi=[c+h for c,h in zip(b[1:4],half)]
        yield 'b',[0,*lo,*hi]
    for i in range(900):
        half=[rng.choice((500,1000,1200,2000,2300,4000))*256 for _ in range(3)]
        sep=[rng.randint(-h*2,h*2) for h in half]
        speed=[rng.randint(-18000,18000) for _ in half]
        if i%4==0:sep[i%3]=half[i%3]
        if i%5==0:speed[i%3]=0
        if i%7==0:speed=[0,0,0]
        yield 'a',[0,*sep,*speed,*half,i%2]
    for i in range(400):
        speed=[rng.randint(-18000,18000) for _ in range(3)]
        normal=rng.choice(planes)[:3]
        yield 'i',[0,*speed,*normal]


def build_probe(output):
    cpp=Path(__file__).parent
    subprocess.run(['c++','-std=c++17','-O2',cpp/'tests/collision_queries.cpp',cpp/'collision.cpp','-o',output],check=True)


def compare(disc, group, grid, regions, planes, input_cases, oracle, executable=None):
    with tempfile.TemporaryDirectory() as tmp:
        tmp=Path(tmp)
        export_collision(disc,group,grid,tmp/'collision.bin')
        if executable is None:
            executable=tmp/'queries'
            build_probe(executable)
        commands=''.join(op+' '+' '.join(map(str,v))+'\n' for op,v in input_cases)
        native=subprocess.run([executable,tmp/'collision.bin'],check=True,text=True,input=commands,capture_output=True)
    result={}
    counts=Counter()
    for (op,params),line in zip(input_cases,native.stdout.splitlines(),strict=True):
        actual=list(map(int,line.split()))
        if op=='s':actual=actual[:5]
        expected=oracle.query(op,params) if oracle else actual
        if actual!=expected:raise ValueError(f"{op} {params}: native {actual}, retail {expected}")
        counts[op]+=1
        hash_=result.setdefault(op,hashlib.sha256())
        hash_.update((' '.join(map(str,[*params,*expected]))+'\n').encode())
    report={'counts':dict(counts),'sha256_by_query':{k:h.hexdigest() for k,h in result.items()},
            'volume_count':sum(map(len,regions)),'oriented_planes':len(planes)}
    if oracle:report['reference_ram_sha256']=oracle.image_hash
    return report


def main():
    arg=argparse.ArgumentParser(description=__doc__)
    arg.add_argument('--cue',type=Path,default=Path(DEFAULT_CUE))
    arg.add_argument('--retail-ram',type=Path,help='Set to run the original R3000A functions locally (requires Unicorn)')
    arg.add_argument('--report',type=Path,help='Write independently generated differential digests')
    args=arg.parse_args()
    if args.report and not args.retail_ram:arg.error('--report requires --retail-ram')
    disc=MissionDisc(args.cue)
    regions,planes=sector_data(disc,4864,4872)
    oracle=Retail(args.retail_ram) if args.retail_ram else None
    report=compare(disc,4864,4872,regions,planes,list(cases(regions,planes)),oracle)
    if args.report:args.report.write_text(json.dumps(report,indent=2)+'\n')
    elif not oracle:
        reference=json.loads(REFERENCE.read_text())
        for key,value in report.items():
            if reference[key]!=value:raise ValueError(f"Reference differs in {key}")
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
