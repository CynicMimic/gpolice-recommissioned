#!/usr/bin/env python3
"""Exercise every verified mutable renderer instruction against original x86."""
import argparse, json, pathlib, resource, struct, subprocess, sys
ROOT=pathlib.Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'scripts'),str(ROOT/'third_party/pcrecomp')]
import integrate_renderer as integration
from tools.lift import difftest as d
from unicorn import Uc,UC_ARCH_X86,UC_MODE_32
from unicorn import x86_const as X
BASE,SIZE,SCRATCH,STACK=0x400000,0x200000,0x580000,0x590000


def main():
    ap=argparse.ArgumentParser();ap.add_argument('--exe',required=True);ap.add_argument('--out',type=pathlib.Path,required=True);ap.add_argument('--optimization',choices=['0','2'],default='2');a=ap.parse_args();a.out.mkdir(parents=True,exist_ok=True)
    changes=integration.replacements(a.exe);manifest=json.loads(integration.MANIFEST.read_text())
    d.BASE=BASE;d.SIZE=SIZE;d.SCRATCH=SCRATCH;d.STACK=STACK;d.DEFAULT_REGS.update(esp=STACK,esi=SCRATCH,edi=SCRATCH+0x100)
    cases=[];invalid=[]
    for row in manifest['instructions']:
        va=int(row['address'],16);original=bytes.fromhex(row['bytes']);variants=[]
        if va in (0x4f210e,0x4f2112):
            rm=(0x43,0x42) if va==0x4f210e else (0x4a,0x4b)
            for r in rm:
                for off in (12,14): variants.append((bytes([0x66,0x8b,r,off]),{}))
            invalid.extend([(va,bytes([0x66,0x8b,0,12])),(va,bytes([0x66,0x8b,rm[0],13]))])
        elif va==0x4f21ca:
            for opcode in (0x78,0x79):
                for sign in (0,1): variants.append((bytes([opcode,0x10]),{'flags':d.EFLAGS_START | (sign<<7)}))
            invalid.append((va,b'\xeb\x10'))
        elif row['instruction'].startswith('mov '):
            for index in (0,1,127,255):variants.append((original[:-4]+struct.pack('<I',SCRATCH+0x1000),{'eax':index}))
        else:
            for value in (0,0xffffffff,0x80000000,0x0000ffff):variants.append((original[:-4]+struct.pack('<I',value),{}))
        for n,(code,extra) in enumerate(variants):
            flags=extra.pop('flags',d.EFLAGS_START | (n&1))
            regs={'eax':0x81234567,'ebx':SCRATCH+0x200,'edx':SCRATCH+0x400,'ecx':0xa123ffff,'edi':0x80000000};regs.update(extra)
            mem={va:code,SCRATCH+0x1000:bytes((i*73+19)&255 for i in range(256)),SCRATCH+0x20c:bytes.fromhex('0180fe7f'),SCRATCH+0x40c:bytes.fromhex('ab12cd34')}
            c=d.Case(f'{va:08x}_{n}',code,regs,mem,undef=('AF',) if row['instruction'].startswith('and ') else ())
            c.va=va;c.flags=flags;cases.append(c)
    def body(c):
        lines=[f'    _flag_k=FK_EFLAGS; _flag_a=0x{c.flags:X}; _flag_b=0; _cf={c.flags&1};',changes[c.va][1]]
        if c.va==0x4f21ca:
            lines+=['    edx=0; goto branch_done;','L_004F21DC:','    edx=1;','branch_done: ;']
        return lines
    d.lift_case=body
    source=d.build_c(cases);src=a.out/'native.c';src.write_text(source);exe=a.out/'native'
    cmd=['cc','-O'+a.optimization,'-I',str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(src),'-o',str(exe),'-lm']
    build=subprocess.run(cmd,capture_output=True,text=True);(a.out/'compile.log').write_text(build.stdout+build.stderr)
    if build.returncode:raise SystemExit(build.returncode)
    run=subprocess.run([str(exe)],capture_output=True,text=True,timeout=60);(a.out/'native-output.txt').write_text(run.stdout+run.stderr)
    if run.returncode:raise SystemExit(run.returncode)
    got=d.parse_output(run.stdout);assert len(got)==len(cases);results=[]
    for c,native in zip(cases,got):
        mu=Uc(UC_ARCH_X86,UC_MODE_32);mu.mem_map(BASE,SIZE)
        for va,data in c.mem.items():mu.mem_write(va,data)
        for name,value in c.start_regs().items():mu.reg_write(d.UC_REGS[name],value)
        mu.reg_write(X.UC_X86_REG_EFLAGS,c.flags);mu.emu_start(c.va,c.va+len(c.code),count=1)
        real={'regs':{n:mu.reg_read(d.UC_REGS[n]) for n in d.REGS},'eflags':mu.reg_read(X.UC_X86_REG_EFLAGS),'mem':{}}
        if c.va==0x4f21ca:
            pc=mu.reg_read(X.UC_X86_REG_EIP);assert pc in (0x4f21cc,0x4f21dc)
            real['regs']['edx']=int(pc==0x4f21dc)
        differences=d.diff(c,native,real)
        results.append({'name':c.name,'passed':not differences,'differences':differences})
    # Unsupported opcode/register/displacement mutations must stop, not invent
    # behavior. Compile one tiny selectable harness so each abort is observed.
    bad_source=d.PRELUDE%(BASE,SIZE)
    for n,(va,code) in enumerate(invalid):
        c=d.Case(f'invalid_{n}',code,mem={va:code});c.va=va;c.flags=d.EFLAGS_START
        bad_source+=d.CASE_FN%(n,c.name,'\n'.join(body(c)))
    bad_source+='int main(int argc,char **argv) { win=calloc(1,WIN_SIZE);g_mem_base=(ptrdiff_t)win-WIN_BASE;switch(atoi(argv[1])) {\n'
    for n,(va,code) in enumerate(invalid):
        bad_source+=f'case {n}: {{ unsigned char b[]={{{d.c_bytes(code)}}};memcpy(win+0x{va-BASE:X},b,sizeof b);case_{n}(); break; }}\n'
    bad_source+='} return 0; }\n';bad_c=a.out/'invalid.c';bad_c.write_text(bad_source);bad_exe=a.out/'invalid'
    bad_cmd=cmd.copy();bad_cmd[bad_cmd.index(str(src))]=str(bad_c);bad_cmd[bad_cmd.index(str(exe))]=str(bad_exe)
    build=subprocess.run(bad_cmd,capture_output=True,text=True);(a.out/'invalid-compile.log').write_text(build.stdout+build.stderr)
    if build.returncode:raise SystemExit(build.returncode)
    aborts=[]
    for n,(va,code) in enumerate(invalid):
        run=subprocess.run([str(bad_exe),str(n)],capture_output=True,timeout=5,preexec_fn=lambda:resource.setrlimit(resource.RLIMIT_CORE,(0,0)))
        aborts.append({'instruction':hex(va),'mutation':code.hex(),'exit_code':run.returncode,'passed':run.returncode==-6})
    report={'instruction_sites':len(changes),'case_count':len(cases),'passed':sum(r['passed'] for r in results),'failed':sum(not r['passed'] for r in results),'invalid_mutations':aborts,'optimization':a.optimization,'scope':'Every identified patched instruction: defined flags and all registers against Unicorn, four operand/control vectors each. AND AF excluded as architecturally undefined. Byte selectors reject unsupported mutations. Does not establish full renderer visual output.','results':results}
    (a.out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='results'},indent=2))
    for r in results:
        if not r['passed']:print(r)
    return bool(report['failed'] or not all(r['passed'] for r in aborts))


if __name__=='__main__':sys.exit(main())
