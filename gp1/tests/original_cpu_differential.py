#!/usr/bin/env python3
"""Differential checks of exact, bounded blocks from the original OEM PC EXE.

This is NOT a whole-game test. Sources never execute under Wine. Each original
block runs in Unicorn x86, and the same bytes pass through pcrecomp's C lifter.
Only the standalone member leaf excludes its RET; all others are explicitly
straight-line sub-blocks, with controlled entry registers/memory.
"""
import argparse, hashlib, json, pathlib, struct, subprocess, sys
ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'third_party/pcrecomp'))
import pefile
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn import x86_const as X
from tools.lift import difftest as d
from tools.lift.lift32 import Lifter
BASE, SIZE, SCRATCH, STACK = 0x400000, 0x200000, 0x580000, 0x590000
md = Cs(CS_ARCH_X86, CS_MODE_32); md.detail = True

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('--exe', required=True); ap.add_argument('--extended', action='store_true'); ap.add_argument('--optimization', choices=['0','2'], default='0'); ap.add_argument('--cc', default='cc'); ap.add_argument('--out', default=str(ROOT/'evidence/cpu')); a=ap.parse_args()
    out=pathlib.Path(a.out); out.mkdir(parents=True, exist_ok=True)
    path=pathlib.Path(a.exe); raw=path.read_bytes(); pe=pefile.PE(data=raw)
    if hashlib.sha256(raw).hexdigest() != '7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25':
        raise SystemExit('Unsupported OEM executable hash')
    def original(va,n): return pe.get_data(va-pe.OPTIONAL_HEADER.ImageBase,n)
    d.BASE=BASE; d.SIZE=SIZE; d.SCRATCH=SCRATCH; d.STACK=STACK
    d.DEFAULT_REGS.update(esp=STACK, esi=SCRATCH, edi=SCRATCH+0x100)
    cases=[]; provenance=[]
    def add(name,start,end,regs={},mem={},undef=(),cw=0x037f,precise=True):
        code=original(start,end-start); insns=list(md.disasm(code,start))
        assert sum(i.size for i in insns)==len(code)
        assert all(not i.mnemonic.startswith('j') and i.mnemonic not in ('call','ret') for i in insns)
        c=d.Case(name,code,regs,mem,undef=undef,precise_carry=precise); c.va=start; c.cw=cw
        cases.append(c)
        provenance.append(dict(name=name,va=f'0x{start:08x}',end_exclusive=f'0x{end:08x}',file_offset=pe.get_offset_from_rva(start-pe.OPTIONAL_HEADER.ImageBase),sha256=hashlib.sha256(code).hexdigest(),bytes=code.hex(),disassembly=[f'{i.address:08x}: {i.mnemonic} {i.op_str}' for i in insns],initial_cw=f'0x{cw:04x}',precise_carry=precise,registers=c.start_regs(),memory={f'0x{k:08x}':v.hex() for k,v in mem.items()},undefined_flags=list(undef)))
    for value in (0,1,0x80000000,0xffffffff):
        add(f'member_leaf_{value:08x}',0x486c9c,0x486ca3,{'eax':SCRATCH},{SCRATCH+0x1e:struct.pack('<I',value)})
    for x,y in ((0,0),(1,1),(-1,32767),(2147483647,32767),(-2147483648,-32768),(123456789,-12345)):
        for precise in (False,True):
            add(f'fixed_mul_adc_{x}_{y}_precise{int(precise)}',0x486cd8,0x486ced,{'ecx':y&0xffffffff,'edx':x&0xffffffff},undef=('OF',),precise=precise)
    for x,y in ((1,16384),(-32768,32767),(32767,-32768),(0,0)):
        add(f'render_fixed_multiply_{x}_{y}',0x4917bd,0x4917cf,{'eax':SCRATCH,'ebp':STACK,'ebx':(y&0xffff)<<16},{SCRATCH+4:struct.pack('<I',(x&0xffff)<<16),STACK-0x28:struct.pack('<i',12345)},undef=('AF','OF'))
    for cw in (pc | rc for pc in (0x007f,0x027f,0x037f) for rc in (0,0x400,0x800,0xc00)):
        for value in (0,1,50,127,255,-32768):
            add(f'game_volume_arithmetic_cw{cw:04x}_{value}',0x428e37,0x428e4c,{'ebp':STACK,'esp':STACK-0x100},{STACK-4:struct.pack('<h',value),0x4fbbe8:original(0x4fbbe8,4),0x4fbbec:original(0x4fbbec,8)},cw=cw)
        for value in (-1.0,0.0,0.5,1.0):
            add(f'game_input_compare_cw{cw:04x}_{value}',0x42caae,0x42cabd,{'esi':SCRATCH,'ebp':STACK},{SCRATCH+4:struct.pack('<f',value),0x4fbc1c:original(0x4fbc1c,8)},cw=cw)
        add(f'crt_fninit_cw{cw:04x}',0x4d8293,0x4d82a4,cw=cw)
        add(f'crt_force_extended_cw{cw:04x}',0x4e5703,0x4e571e,cw=cw)
        # Exact original CRT block; vectors expose precision AND rounding control,
        # extended exponent range and signed values, rather than just matching 1.
        def ext(m,e=0x3fff): return struct.pack('<QH',m,e)
        one=ext(0x8000000000000000)
        vectors=[('low_bit',ext(0x8000000000000001),one),
                 ('half_single',ext(0x8000008000000000),one),
                 ('above_single',ext(0x8000008000000001),one),
                 ('half_double',ext(0x8000000000000400),one),
                 ('above_double',ext(0x8000000000000401),one),
                 ('negative',ext(0x8000000000000001,0xbfff),one),
                 ('wide_exponent',ext(0x8000000000000001,0x47cf),one),
                 ('multiply',ext(0x9123456789abcdef),ext(0x8123456789abcdef)),
                 ('negative_zero',ext(0,0x8000),one)]
        for name,ext_a,ext_b in vectors:
            add(f'crt_tbyte_multiply_cw{cw:04x}_{name}',0x4e575d,0x4e5765,{'eax':SCRATCH,'edx':SCRATCH+16,'ebx':SCRATCH+32},{SCRATCH:ext_a,SCRATCH+16:ext_b},cw=cw)
    def lift(case):
        l=Lifter(precise_carry=case.precise_carry); l._labels=set(); l._jump_targets=set(); l._flag_state=None
        return ['    '+line for i in md.disasm(case.code,case.va) for line in l.lift_instruction(i)]
    d.lift_case=lift
    # Keep upstream shared files unchanged; set each case's actual CW explicitly.
    source=d.build_c(cases)
    for i,c in enumerate(cases): source=source.replace(f'    case_{i}();',f'    g_fpu_cw = 0x{c.cw:04X};\n    case_{i}();\n    printf("CW %04X\\n", g_fpu_cw);')
    src=out/'original-blocks-generated.c'; src.write_text(source)
    exe=out/'original-blocks-native'; compiler=a.cc
    cmd=[compiler,'-O'+a.optimization,'-g','-w','-I',str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(src),'-o',str(exe),'-lm']
    if a.extended: cmd.insert(1,'-DRECOMP_X87_EXTENDED=1')
    build=subprocess.run(cmd,capture_output=True,text=True); (out/'compile.log').write_text(build.stdout+build.stderr)
    if build.returncode: raise SystemExit(build.returncode)
    run=subprocess.run([str(exe)],capture_output=True,text=True); (out/'native-output.txt').write_text(run.stdout+run.stderr)
    if run.returncode: raise SystemExit(run.returncode)
    lifted=d.parse_output(run.stdout); cws=[int(line.split()[1],16) for line in run.stdout.splitlines() if line.startswith('CW ')]
    results=[]
    for i,c in enumerate(cases):
        mu=Uc(UC_ARCH_X86,UC_MODE_32); mu.mem_map(BASE,SIZE); mu.mem_write(c.va,c.code)
        for va,data in c.mem.items(): mu.mem_write(va,data)
        for reg,value in c.start_regs().items(): mu.reg_write(d.UC_REGS[reg],value)
        mu.reg_write(X.UC_X86_REG_EFLAGS,d.EFLAGS_START); mu.reg_write(X.UC_X86_REG_FPCW,c.cw)
        before=bytearray(mu.mem_read(BASE,SIZE)); mu.emu_start(c.va,c.va+len(c.code),count=1000); after=bytearray(mu.mem_read(BASE,SIZE))
        real=dict(regs={n:mu.reg_read(d.UC_REGS[n]) for n in d.REGS},eflags=mu.reg_read(X.UC_X86_REG_EFLAGS),mem=d.mem_diff(before,after),fp_depth=d.fpu_depth(mu),st=[])
        differences=d.diff(c,lifted[i],real); actual_cw=mu.reg_read(X.UC_X86_REG_FPCW)
        if cws[i]!=actual_cw: differences.append(('x87 CW',f'{cws[i]:04x}',f'{actual_cw:04x}'))
        results.append(dict(name=c.name,passed=not differences,differences=differences,reference=real,lifted=lifted[i],reference_cw=f'0x{actual_cw:04x}',lifted_cw=f'0x{cws[i]:04x}'))
    commit=subprocess.check_output(['git','-C',str(ROOT/'third_party/pcrecomp'),'rev-parse','HEAD'],text=True).strip()
    report=dict(scope='Original executable straight-line blocks under controlled input; no startup/menu/mission proof. Unicorn is an emulator reference, not physical x87 hardware. Live in-game x87 control-word state not observed.',executable=str(path),executable_sha256=hashlib.sha256(raw).hexdigest(),pcrecomp_commit=commit,extended_backend=a.extended,compiler_command=cmd,case_count=len(cases),passed=sum(r['passed'] for r in results),failed=sum(not r['passed'] for r in results),cases=provenance,results=results)
    (out/'original-cpu-results.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:report[k] for k in ('executable_sha256','pcrecomp_commit','case_count','passed','failed')},indent=2))
    for r in results:
        if not r['passed']: print(r['name'],r['differences'][:12])
    return 1 if report['failed'] else 0
if __name__=='__main__': sys.exit(main())
