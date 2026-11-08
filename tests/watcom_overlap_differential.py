#!/usr/bin/env python3
"""Full original Watcom strstr, including overlapping instruction streams.

Generate its CFG normally and execute the lifted function independently of
Windows/runtime/game data. Compare all modeled registers, flags and written
memory against the original bytes in Unicorn, then check the result against
Python's substring search. Generated original code stays in the chosen output.
"""
import argparse, hashlib, importlib.util, json, pathlib, struct, subprocess, sys
ROOT=pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'third_party/pcrecomp'))
from tools.lift import difftest as d
from tools.lift.lift32 import Lifter
from tools.pe.pe_analyze import analyze_pe
from tools.disasm.disasm32 import Disassembler
from unicorn import Uc,UC_ARCH_X86,UC_MODE_32
from unicorn import x86_const as X
BASE,SIZE,SCRATCH,STACK=0x400000,0x200000,0x580000,0x590000
ENTRY,END,RETURN=0x484f4c,0x48500a,0xdead0000

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--exe',required=True);ap.add_argument('--out',required=True);ap.add_argument('--optimization',choices=['0','2'],default='0');ap.add_argument('--lifter-source');a=ap.parse_args()
    out=pathlib.Path(a.out);out.mkdir(parents=True,exist_ok=True);path=pathlib.Path(a.exe);raw=path.read_bytes();digest=hashlib.sha256(raw).hexdigest()
    if digest!='7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25':raise SystemExit('Unsupported OEM executable')
    cls=Lifter
    if a.lifter_source:
        spec=importlib.util.spec_from_file_location('tools.lift.overlap_test_lifter',a.lifter_source);mod=importlib.util.module_from_spec(spec);spec.loader.exec_module(mod);cls=mod.Lifter
    info=analyze_pe(str(path));dis=Disassembler(raw,info.image_base,info.sections);func=dis.disassemble_function(ENTRY);code=dis.read_bytes(ENTRY,END-ENTRY)
    generated=cls().lift_function(func)
    d.BASE=BASE;d.SIZE=SIZE;d.SCRATCH=SCRATCH;d.STACK=STACK;d.DEFAULT_REGS.update(esp=STACK,esi=SCRATCH,edi=SCRATCH+0x100)
    examples=[(b'',b''),(b'abc',b''),(b'',b'ab'),(b'abc',b'a'),(b'abc',b'z'),(b'abc',b'ab'),(b'abc',b'bc'),(b'abc',b'abc'),(b'abc',b'abcd'),(b'ababac',b'abac'),(b'aaaaab',b'aaab'),(b' KEY_ESC\n',b'KEY_ESC'),(b' KEY_ESC\n',b'KEY_UP'),(b' KEY_ESC\n',b'KEY_1')]
    # Systematic boundary/overlap cases: repeated first characters stress the
    # search continuation as well as found/not-found and the one-byte shortcut.
    for h in [b'a'*n+b'b' for n in (0,1,2,7,31)]:
        for needle in (b'a',b'b',b'ab',b'aab',b'aaab',b'ac',b'ba',b'bb'):examples.append((h,needle))
    cases=[]
    for i,(hay,needle) in enumerate(examples):
        c=d.Case(f'strstr_{i}',code,regs={'eax':SCRATCH,'edx':SCRATCH+0x100},mem={SCRATCH:hay+b'\0',SCRATCH+0x100:needle+b'\0',STACK:struct.pack('<I',RETURN)})
        c.hay=hay;c.needle=needle;cases.append(c)
    d.lift_case=lambda c:['    sub_00484F4C();','    RECOMP_FLAGS_IN();']
    source=d.build_c(cases).replace('    out_eflags = 0;', '    g_seg_ds=0x10; g_seg_es=0x10; g_seg_ss=0x10; g_seg_cs=8;\n    out_eflags = 0;');source=source.replace('static void case_0(void)',generated+'\n\nstatic void case_0(void)',1)
    src=out/'original-strstr-generated.c';src.write_text(source);exe=out/'original-strstr-native'
    cmd=['cc','-O'+a.optimization,'-I',str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(src),'-o',str(exe),'-lm']
    compile=subprocess.run(cmd,capture_output=True,text=True);(out/'compile.log').write_text(compile.stdout+compile.stderr)
    if compile.returncode:return compile.returncode
    # A broken generator can crash. Keep that as evidence, without core files.
    import resource
    run=subprocess.run([str(exe)],capture_output=True,text=True,timeout=15,preexec_fn=lambda:resource.setrlimit(resource.RLIMIT_CORE,(0,0)))
    (out/'native-output.txt').write_text(run.stdout+run.stderr)
    if run.returncode:
        report=dict(executable_sha256=digest,scope='Whole original strstr; isolated data and Unicorn reference, no game acceptance.',case_count=len(cases),native_exit_code=run.returncode,lifter_source=a.lifter_source or 'current',compiler_command=cmd)
        (out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));return 1
    lifted=d.parse_output(run.stdout);results=[]
    for c,got in zip(cases,lifted):
        mu=Uc(UC_ARCH_X86,UC_MODE_32);mu.mem_map(BASE,SIZE);mu.mem_write(ENTRY,code)
        # Real flat 32-bit protected-mode segments are needed for PUSH/POP ES;
        # Unicorn's default segment cache does not suffice for this CRT code.
        gdt=BASE+SIZE-0x1000;mu.mem_write(gdt,struct.pack('<QQQ',0,0x00cf9b000000ffff,0x00cf93000000ffff));mu.reg_write(X.UC_X86_REG_GDTR,(0,gdt,23,0))
        for reg,value in [(X.UC_X86_REG_CS,8),(X.UC_X86_REG_DS,16),(X.UC_X86_REG_ES,16),(X.UC_X86_REG_SS,16)]:mu.reg_write(reg,value)
        for va,blob in c.mem.items():mu.mem_write(va,blob)
        for reg,value in c.start_regs().items():mu.reg_write(d.UC_REGS[reg],value)
        mu.reg_write(X.UC_X86_REG_EFLAGS,d.EFLAGS_START);before=bytearray(mu.mem_read(BASE,SIZE));
        try:mu.emu_start(ENTRY,RETURN,count=10000)
        except Exception:
            print(c.name,c.hay,c.needle,hex(mu.reg_read(X.UC_X86_REG_EIP)),{n:hex(mu.reg_read(d.UC_REGS[n])) for n in d.REGS});raise
        after=bytearray(mu.mem_read(BASE,SIZE))
        real=dict(regs={n:mu.reg_read(d.UC_REGS[n]) for n in d.REGS},eflags=mu.reg_read(X.UC_X86_REG_EFLAGS),mem=d.mem_diff(before,after),fp_depth=d.fpu_depth(mu),st=[])
        diff=d.diff(c,got,real);offset=c.hay.find(c.needle);expected=SCRATCH+offset if offset>=0 else 0
        if real['regs']['eax']!=expected:diff.append(('reference vs expected',real['regs']['eax'],expected))
        results.append(dict(name=c.name,haystack=c.hay.decode(),needle=c.needle.decode(),passed=not diff,differences=diff,expected_pointer=expected,native_pointer=got['regs']['eax'],reference_pointer=real['regs']['eax']))
    report=dict(executable_sha256=digest,scope='Whole original strstr; all modeled registers/flags/written bytes versus Unicorn plus expected substring result. No game acceptance.',case_count=len(cases),passed=sum(r['passed'] for r in results),failed=sum(not r['passed'] for r in results),compiler_command=cmd,inserted_gotos=[line.strip() for line in generated.splitlines() if 'actual block fallthrough' in line],results=results)
    (out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:report[k] for k in ['case_count','passed','failed','inserted_gotos']},indent=2))
    for r in results:
        if not r['passed']:print(r['name'],r['differences'][:10])
    return bool(report['failed'])
if __name__=='__main__':sys.exit(main())
