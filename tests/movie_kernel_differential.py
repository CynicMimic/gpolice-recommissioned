#!/usr/bin/env python3
"""Offline oracle: captured original x86 in Unicorn versus native fixed C.

Unicorn is a TEST-ONLY dependency. The application does not import, link or
invoke it. The original bytes are never executed as host instructions. Inputs
are a private GDB heap capture with explicit addresses, never redistributed.
"""
import argparse
import ctypes as C
import hashlib
import json
import os
from pathlib import Path
import random
import resource
import signal
import struct
import subprocess
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn.x86_const import (UC_X86_REG_EAX, UC_X86_REG_EBX, UC_X86_REG_ECX,
                              UC_X86_REG_EDX, UC_X86_REG_ESI, UC_X86_REG_EDI,
                              UC_X86_REG_EBP, UC_X86_REG_ESP, UC_X86_REG_EFLAGS)

ROOT=Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument('--heap',type=Path,required=True)
for name,value in [('heap-base',0x12170000),('context',0x121700b0),('lookup',0x1217c2c0),
                   ('code',0x121bcac0),('table',0x121c6700)]:
    ap.add_argument('--'+name,type=lambda s:int(s,0),default=value)
ap.add_argument('--build-dir',type=Path,default=ROOT/'local/movie-kernel-differential')
ap.add_argument('--report',type=Path,required=True)
args=ap.parse_args()
resource.setrlimit(resource.RLIMIT_CORE,(0,0))
args.build_dir.mkdir(parents=True,exist_ok=True)
bridge=args.build_dir/'bridge.so'
subprocess.run(['cc','-std=c11','-O2','-shared','-fPIC','-Wall','-Wextra','-Werror',
                '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),
                str(ROOT/'tests/movie_kernel_bridge.c'),str(ROOT/'src/movie_kernel.c'),
                '-o',str(bridge)],check=True)
lib=C.CDLL(str(bridge.resolve()))
lib.movie_test_init.restype=C.c_int
lib.movie_test_memory.argtypes=[C.c_uint32];lib.movie_test_memory.restype=C.c_void_p
lib.movie_test_call.argtypes=[C.c_uint32,C.POINTER(C.c_uint32)];lib.movie_test_call.restype=C.c_int
lib.gp_movie_bind.argtypes=[C.c_uint32,C.c_uint32]
lib.gp_movie_unbind.argtypes=[]
assert lib.movie_test_init()
def write(address,data): C.memmove(lib.movie_test_memory(address),data,len(data))
def read(address,size): return C.string_at(lib.movie_test_memory(address),size)
def word(address): return struct.unpack('<I',read(address,4))[0]
def setword(address,value):write(address,struct.pack('<I',value))
raw=args.heap.read_bytes()
assert args.heap_base%4096==0 and len(raw)%4096==0
write(args.heap_base,raw)
setword(0x52b01c,args.code);setword(0x52b018,args.table)
input_base=word(args.context+0xa0);output=args.context+0x120
assert args.heap_base<=input_base<input_base+130<=args.heap_base+len(raw)
assert args.heap_base<=args.lookup<args.lookup+0x40000<=args.heap_base+len(raw)
entries=[word(args.table+4*i) for i in range(256)]
regs_names=['g_eax','g_ebx','g_ecx','g_edx','g_esi','g_edi','g_ebp','g_esp',
            'g_flag_k','g_flag_a','g_flag_b','g_flag_cf']
for i,name in enumerate(regs_names):C.c_uint32.in_dll(lib,name).value=0x13245364+i
before=[C.c_uint32.in_dll(lib,name).value for name in regs_names]
lib.gp_movie_bind(args.context,args.lookup)
assert before==[C.c_uint32.in_dll(lib,name).value for name in regs_names]

# Registration is narrow: unknown addresses, modified code, altered table
# entries and a replaced global table/base are strict dispatch misses.
dummy=(C.c_uint32*9)(*([0x23456789]*8+[0x202]))
for target in [args.code-1,entries[3]+1,args.code+0x9c40,0xdeadbeef]:
    assert not lib.movie_test_call(target,dummy)
old=read(entries[3],1);write(entries[3],bytes([old[0]^1]))
assert not lib.movie_test_call(entries[3],dummy);write(entries[3],old)
old_table=word(args.table+12);setword(args.table+12,old_table+1)
assert not lib.movie_test_call(entries[3],dummy);setword(args.table+12,old_table)
for address in (0x52b018,0x52b01c):
    old=word(address);setword(address,old+4)
    assert not lib.movie_test_call(entries[3],dummy);setword(address,old)
# Identical bytes left behind by an arena free/reuse must not retain aliases.
before=[C.c_uint32.in_dll(lib,name).value for name in regs_names]
lib.gp_movie_unbind()
assert before==[C.c_uint32.in_dll(lib,name).value for name in regs_names]
for address in entries:assert not lib.movie_test_call(address,dummy)
lib.gp_movie_bind(args.context,args.lookup)
# Invalid complete families abort before becoming callable.
for address in (entries[255]+5,args.table+4,args.context+0xa0):
    pid=os.fork()
    if not pid:
        write(address,bytes([read(address,1)[0]^1]))
        lib.gp_movie_bind(args.context,args.lookup)
        os._exit(91)
    _,status=os.waitpid(pid,0)
    assert os.WIFSIGNALED(status) and os.WTERMSIG(status)==signal.SIGABRT

oracle=Uc(UC_ARCH_X86,UC_MODE_32)
oracle.mem_map(args.heap_base,len(raw));oracle.mem_write(args.heap_base,raw)
stack=0x104ffb04;stop=0x0f000000
oracle.mem_map(stack&~4095,4096);oracle.mem_map(stop,4096)
oracle.mem_write(stack,struct.pack('<I',stop));write(stack,struct.pack('<I',stop))
reg_ids=[UC_X86_REG_EAX,UC_X86_REG_EBX,UC_X86_REG_ECX,UC_X86_REG_EDX,
         UC_X86_REG_ESI,UC_X86_REG_EDI,UC_X86_REG_EBP,UC_X86_REG_ESP,UC_X86_REG_EFLAGS]
rng=random.Random(0x19971997)
captured_input=read(input_base,130)
captured_lookup=read(args.lookup,0x40000)
count=0
for pattern in range(4):
    # Real lookup data, then randomized/overflow-heavy lookups. All signed
    # coefficient bit patterns exercise the original AND 0x7ff0 indexing.
    lookup=captured_lookup if pattern<2 else rng.randbytes(0x40000)
    write(args.lookup,lookup);oracle.mem_write(args.lookup,lookup)
    coeff=captured_input if not pattern else (rng.randbytes(130) if pattern<3 else bytes([255,255])*65)
    write(input_base,coeff);oracle.mem_write(input_base,coeff)
    for mask in range(256):
        for column in range(8):
            initial=[rng.getrandbits(32) for _ in range(9)]
            initial[0]=entries[mask];initial[1]=input_base+column*2;initial[7]=stack
            initial[8]=0x202|(rng.getrandbits(12)&0xcd5)
            original=(C.c_uint32*9)(*initial)
            sentinel=rng.randbytes(128);write(output,sentinel);oracle.mem_write(output,sentinel)
            for register,value in zip(reg_ids,initial):oracle.reg_write(register,value)
            oracle.emu_start(entries[mask],stop,count=4096)
            expected=[oracle.reg_read(register) for register in reg_ids]
            assert expected[7]==stack+4,('oracle did not reach RET',pattern,mask,column)
            assert lib.movie_test_call(entries[mask],original)
            actual=list(original)
            # AF is explicitly undefined after TEST for nonzero kernels.
            flag_mask=0xcd5 if not mask else 0xcc5
            expected[8]&=flag_mask;actual[8]&=flag_mask
            assert actual==expected,('registers',pattern,mask,column,actual,expected)
            assert read(args.heap_base,len(raw))==bytes(oracle.mem_read(args.heap_base,len(raw))),('memory',pattern,mask,column)
            count+=1
    print(f'pattern {pattern}: all 256 masks and eight columns passed',flush=True)
report={'status':'pass','oracle':'Unicorn x86-32, isolated offline test only',
        'cases':count,'masks':256,'column_suffixes':8,'input_patterns':4,
        'compared':'all eight integer registers, defined arithmetic flags and DF, entire captured heap',
        'binding':'all 256 original generated byte templates; modeled integer/flag state unchanged',
        'rejection_checks':'unknown/interior addresses, modified selected code, table slots and global identities; corrupt binding aborts; unbind revokes all aliases without CPU-state changes and fresh binding recovers',
        'heap_sha256':hashlib.sha256(raw).hexdigest(),
        'kernel_source_sha256':hashlib.sha256((ROOT/'src/movie_kernel.c').read_bytes()).hexdigest(),
        'addresses':{name:hex(getattr(args,name)) for name in ['heap_base','context','lookup','code','table']},
        'limits':'Single captured allocation generation; synthetic relocation is covered separately by the C unit test. No movie/audio/visual correctness claim.'}
args.report.parent.mkdir(parents=True,exist_ok=True)
args.report.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
