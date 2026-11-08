#!/usr/bin/env python3
"""Generate real x86 polling loops, then test them on two HLE guest threads.

No original game bytes are needed. --negative-controls proves that disabling
probes hangs; --old-host can also check a prior incomplete context saver.
"""
import argparse, json, pathlib, subprocess, sys
ROOT=pathlib.Path(__file__).resolve().parents[1]
PC=ROOT/'third_party/pcrecomp'; sys.path.insert(0,str(PC))
from capstone import Cs,CS_ARCH_X86,CS_MODE_32
from tools.disasm.disasm32 import Instruction,BasicBlock,Function
from tools.lift.lift32 import Lifter
from tools.lift.generate import lift_function_linear
cs=Cs(CS_ARCH_X86,CS_MODE_32);cs.detail=True
def decode(code,base=0x401000):
    return [Instruction(i.address,i.size,i.mnemonic,i.op_str,bytes(i.bytes),list(i.operands)) for i in cs.disasm(bytes.fromhex(code),base)]
def probes():
    # Direct/self edges, LOOP/JECXZ variants, cross-function recursion/tails,
    # computed switches/tails and computed-return transfers.
    cases={'jmp-self':'ebfe','jcc-self':'74fe','loop-self':'e2fe','loope-self':'e1fe','loopne-self':'e0fe','jecxz-self':'e3fe','jcxz-self':'67e3fd','call-back':'e8fbffffff','jmp-reg':'ffe0','jmp-mem':'ff20','call-reg':'ffd0'}
    for name,code in cases.items():
        text='\n'.join(Lifter().lift_instruction(decode(code)[0]));assert text.count('RECOMP_BACKEDGE();')==1,(name,text)
    for code in ['eb01','7401','e201','e801000000']:
        assert not any('RECOMP_BACKEDGE' in s for s in Lifter().lift_instruction(decode(code)[0]))
    assert 'RECOMP_BACKEDGE' in '\n'.join(Lifter(computed_ret=True).lift_instruction(decode('c3')[0]))
    return list(cases)+['computed-return','forward-edges-uninstrumented']
def body(linear=False):
    ins=decode('8b44240480380074fbc20400') # mov eax,[esp+4]; cmp byte[eax],0; je cmp; ret4
    if linear:return lift_function_linear(Lifter(),'sub_00401000',ins,{0x401000,0x401004,0x401009},0x401000)
    f=Function(0x401000,name='sub_00401000');f.blocks={
      0x401000:BasicBlock(0x401000,0x401004,ins[:1]),
      0x401004:BasicBlock(0x401004,0x401009,ins[1:3]),
      0x401009:BasicBlock(0x401009,0x40100c,ins[3:],is_exit=True)}
    return Lifter().lift_function(f)
def run_case(out,name,opt,linear=False,negative=None,old_host=None,every=1):
    folder=out/name;folder.mkdir(parents=True,exist_ok=True)
    source=body(linear)
    assert source.count('RECOMP_BACKEDGE();')==1,source
    if negative=='no-probes':source=source.replace('RECOMP_BACKEDGE();','/* intentionally disabled negative control */')
    (folder/'backedge_poll.h').write_text(source+'\n')
    host=PC/'runtime/win32hle/host_lite.c'
    if negative=='old-context':host=pathlib.Path(old_host).resolve()
    cmd=['cc','-O'+opt,'-g','-UNDEBUG','-DRECOMP_X87_EXTENDED=1','-DRECOMP_STRICT_DISPATCH=1','-DRECOMP_YIELD_EVERY='+str(every)]
    if linear:cmd+=['-DRECOMP_LOCAL_REGS=1']
    for path in [folder,PC/'runtime/win32hle',PC/'runtime/recomp32',ROOT/'local/sdk/usr/include',ROOT/'local/sdk/usr/include/SDL2',ROOT/'local/sdk/usr/include/x86_64-linux-gnu']:cmd+=['-I',str(path)]
    cmd += [str(ROOT/'tests/backedge_threads.c'),str(host),str(ROOT/'build/libhle.a'),'-l:libSDL2-2.0.so.0','-l:libSDL2_ttf-2.0.so.0','-lpthread','-lm','-o',str(folder/'test')]
    c=subprocess.run(cmd,capture_output=True,text=True);(folder/'compile.log').write_text(c.stdout+c.stderr)
    assert c.returncode==0,c.stderr
    try:
        import resource
        r=subprocess.run([str(folder/'test')],capture_output=True,text=True,timeout=2 if negative else 10,preexec_fn=lambda:resource.setrlimit(resource.RLIMIT_CORE,(0,0)))
        output=r.stdout+r.stderr;code=r.returncode
    except subprocess.TimeoutExpired as e:output=(e.stdout or b'').decode()+(e.stderr or b'').decode();code='timeout'
    (folder/'run.log').write_text(output)
    passed=code=='timeout' if negative=='no-probes' else (isinstance(code,int) and code!=0) if negative else code==0
    return dict(name=name,passed=passed,exit=code,negative_control=negative,output=output.strip(),compiler=cmd)
def main():
    p=argparse.ArgumentParser();p.add_argument('--out',required=True);p.add_argument('--negative-controls',action='store_true');p.add_argument('--old-host');a=p.parse_args();out=pathlib.Path(a.out).resolve();out.mkdir(parents=True,exist_ok=True)
    coverage=probes();results=[run_case(out,'cfg-o0','0'),run_case(out,'cfg-o2','2'),run_case(out,'linear-local-o2','2',True),run_case(out,'cfg-default-interval','2',every=65536)]
    if a.negative_controls:results += [run_case(out,'negative-no-probes','2',negative='no-probes')]
    if a.old_host:results += [run_case(out,'negative-old-context','2',negative='old-context',old_host=a.old_host)]
    report=dict(generator_coverage=coverage,results=results,passed=all(r['passed'] for r in results));(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));return not report['passed']
if __name__=='__main__':sys.exit(main())
