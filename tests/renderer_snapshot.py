#!/usr/bin/env python3
"""Replay a real renderer-entry capture in native C and original x86 (Unicorn)."""
import argparse, hashlib, json, pathlib, re, resource, struct, subprocess, sys
ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT/'scripts'), str(ROOT/'third_party/pcrecomp')]
import integrate_renderer as integration
from tools.lift import difftest as d
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn import x86_const as X


def main():
    ap=argparse.ArgumentParser(); ap.add_argument('--exe',required=True); ap.add_argument('--capture',type=pathlib.Path,required=True); ap.add_argument('--out',type=pathlib.Path,required=True); ap.add_argument('--optimization',choices=['0','2'],default='2'); ap.add_argument('--unpatched',action='store_true'); a=ap.parse_args()
    a.out.mkdir(parents=True,exist_ok=True)
    state=json.loads((a.capture/'state.json').read_text()); entry=state['entry']; regs=state['registers']
    ranges=[(r['start'],(a.capture/r['path']).read_bytes()) for r in state['ranges']]
    sources=[p.read_text() for p in (ROOT/'generated').glob('recomp_*.c') if f'void sub_{entry:08X}(void)' in p.read_text()]
    assert len(sources)==1
    function=f'void sub_{entry:08X}(void) {{'+sources[0].split(f'void sub_{entry:08X}(void) {{',1)[1].split('\nvoid ',1)[0]
    changes=integration.replacements(a.exe)
    manifest=json.loads(integration.MANIFEST.read_text())
    mutable={int(site,16)+i for row in manifest['instructions'] for site,patch in row['patches'].items() for i in range(patch['size'])}
    raw=pathlib.Path(a.exe).read_bytes();info=integration.analyze_pe(a.exe);dis=integration.Disassembler(raw,info.image_base,info.sections)
    md=integration.Cs(integration.CS_ARCH_X86,integration.CS_MODE_32)
    addresses={int(v,16) for v in re.findall(r'/\* 0x([0-9A-F]{8}):',function)}
    for va in addresses:
        original=next(md.disasm(dis.read_bytes(va,15),va,count=1))
        start,data=next((start,data) for start,data in ranges if start<=va and va+original.size<=start+len(data))
        captured=data[va-start:va-start+original.size]
        if any(x!=y and va+i not in mutable for i,(x,y) in enumerate(zip(original.bytes,captured))):
            raise ValueError(f'Capture has unrecognized instruction mutation at {va:08x}')
    if a.unpatched:
        for old,new in changes.values(): function=function.replace(new,old)
    else: function,_=integration.transform(function,changes)
    max_address=max(start+len(data) for start,data in ranges)
    source=d.PRELUDE % (0,max_address)
    source+=function+'\nint main(void) {\n    win=calloc(1,WIN_SIZE); if(!win) return 70; g_mem_base=(ptrdiff_t)win;\n'
    for index,(start,data) in enumerate(ranges):
        # Paths are C literals, never shell interpolations.
        path=str((a.capture/state['ranges'][index]['path']).resolve())
        source+=f'    {{ FILE *f=fopen({json.dumps(path)},"rb"); if(!f || fread(win+0x{start:X},1,{len(data)},f)!={len(data)}) return 71; fclose(f); }}\n'
    for name,value in regs.items(): source+=f'    g_{name}=0x{value:X}u;\n'
    source+='    printf("INITIAL %08X\\n",recomp_eflags(g_flag_k,g_flag_a,g_flag_b,g_flag_cf,1));\n'
    source+=f'    sub_{entry:08X}();\n    printf("CASE 0\\n");\n'
    source+='    printf("R %08X %08X %08X %08X %08X %08X %08X %08X\\n",g_eax,g_ecx,g_edx,g_ebx,g_esp,g_ebp,g_esi,g_edi);\n'
    source+='    printf("F %08X\\n",recomp_eflags(g_flag_k,g_flag_a,g_flag_b,g_flag_cf,1));\n'
    for index,(start,data) in enumerate(ranges):
        path=str((a.capture/state['ranges'][index]['path']).resolve())
        source+=f'    {{ unsigned char *before=malloc({len(data)}); FILE *f=fopen({json.dumps(path)},"rb"); if(!before || !f || fread(before,1,{len(data)},f)!={len(data)}) return 72; fclose(f); for(unsigned i=0;i<{len(data)};i++) if(before[i]!=win[0x{start:X}+i]) printf("M %08X %02X\\n",0x{start:X}+i,win[0x{start:X}+i]); free(before); }}\n'
    source+='    puts("ENDCASE"); free(win); return 0; }\n'
    src=a.out/'native.c'; src.write_text(source); native=a.out/'native'
    cmd=['cc','-O'+a.optimization,'-I',str(ROOT/'third_party/pcrecomp/runtime/recomp32'),str(src),'-o',str(native),'-lm']
    build=subprocess.run(cmd,capture_output=True,text=True); (a.out/'compile.log').write_text(build.stdout+build.stderr)
    if build.returncode: raise SystemExit(build.returncode)
    run=subprocess.run([str(native)],capture_output=True,text=True,timeout=30,preexec_fn=lambda:resource.setrlimit(resource.RLIMIT_CORE,(0,0)))
    (a.out/'native-output.txt').write_text(run.stdout+run.stderr)
    report={'entry':hex(entry),'optimization':a.optimization,'unpatched':a.unpatched,'native_exit_code':run.returncode,'original_instruction_bytes_verified':len(addresses),'captured_ranges':[{'start':hex(start),'size':len(data),'sha256':hashlib.sha256(data).hexdigest()} for start,data in ranges]}
    if run.returncode:
        (a.out/'results.json').write_text(json.dumps(report,indent=2)+'\n'); print(json.dumps(report,indent=2)); return 1
    native_state=d.parse_output(run.stdout)[0]; initial=int(re.search(r'INITIAL ([0-9A-F]+)',run.stdout)[1],16)
    mu=Uc(UC_ARCH_X86,UC_MODE_32)
    for start,data in ranges: mu.mem_map(start,len(data)); mu.mem_write(start,data)
    for name in d.REGS: mu.reg_write(d.UC_REGS[name],regs[name])
    mu.reg_write(X.UC_X86_REG_EFLAGS,initial)
    stop=struct.unpack('<I',mu.mem_read(regs['esp'],4))[0]
    hits={va:0 for va in changes}
    def executed(uc,address,size,user):
        if address in hits: hits[address]+=1
    mu.hook_add(UC_HOOK_CODE,executed)
    mu.emu_start(entry,stop,count=1000000)
    if mu.reg_read(X.UC_X86_REG_EIP)!=stop: raise RuntimeError('Original routine did not return within instruction budget')
    real={'regs':{n:mu.reg_read(d.UC_REGS[n]) for n in d.REGS},'eflags':mu.reg_read(X.UC_X86_REG_EFLAGS),'mem':{}}
    for start,before in ranges:
        after=bytes(mu.mem_read(start,len(before)))
        for offset,(x,y) in enumerate(zip(before,after)):
            if x!=y: real['mem'][start+offset]=y
    differences=d.diff(d.Case('captured_renderer',b''),native_state,real)
    report.update(passed=not differences,differences=differences,changed_bytes=len(real['mem']),registers=real['regs'],eflags=hex(real['eflags']),patched_instruction_hits={hex(va):n for va,n in hits.items() if n},scope='Whole original routine on captured real mission-entry memory/registers; native C versus Unicorn original instruction semantics, including self-patching stores. No whole-game or visual acceptance.')
    (a.out/'results.json').write_text(json.dumps(report,indent=2)+'\n'); print(json.dumps(report,indent=2)); return bool(differences)


if __name__=='__main__': sys.exit(main())
