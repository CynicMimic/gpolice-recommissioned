#!/usr/bin/env python3
"""Haze GPU checks and deterministic benchmark inside an owned headless display; never host input."""
from pathlib import Path
import argparse,hashlib,json,os,subprocess,sys,time
from private_audio import PrivateAudio
from probe_wayland import stop_owned
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--runtime',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
p.add_argument('--child',action='store_true')
p.add_argument('--benchmark',action='store_true')
p.add_argument('--reference',type=Path)
p.add_argument('--suite',action='store_true')
p.add_argument('--reverse',action='store_true',help='Run candidate before reference in each benchmark pair')
a=p.parse_args();a.output=a.output.resolve();a.runtime=a.runtime.resolve()
if a.child:
    assert Path(os.environ['XDG_RUNTIME_DIR']).name.startswith('gpolice-private-audio-')
    os.environ['SDL_VIDEODRIVER']='x11'
    commands=([['ctest','--test-dir',str(ROOT/'build'),'--output-on-failure','-j','4']] if a.suite else
        [[str(ROOT/'build/haze-pixels-test')]])
    if a.reference and not a.benchmark and not a.suite:
        commands.insert(0,[str(a.reference.resolve())])
    if a.benchmark:
        commands=[]
        binaries=[a.reference,ROOT/'build/haze-benchmark'] if a.reference else [ROOT/'build/haze-benchmark']
        if a.reverse:binaries.reverse()
        for sample in (0,2,4):
            for binary in binaries:
                commands.append([str(binary.resolve()),str(sample)])
    results=[]
    for command in commands:
        digest=hashlib.sha256(Path(command[0]).read_bytes()).hexdigest() if not a.suite else None
        env=os.environ.copy()
        if a.reference and not a.benchmark and not a.suite:
            env['GP_HAZE_PIXEL_DUMP']=str(a.output/f'pixels-{len(results)}.rgb')
        result=subprocess.run(command,env=env,capture_output=True,text=True,timeout=600)
        text=result.stdout+result.stderr;(a.output/f'run-{len(results)}.log').write_text(text)
        results.append(dict(command=command,returncode=result.returncode,binary_sha256=digest))
        if result.returncode:break
    if a.reference and not a.benchmark and not a.suite and len(results)==2 and not any(r['returncode'] for r in results):
        before=(a.output/'pixels-0.rgb').read_bytes();after=(a.output/'pixels-1.rgb').read_bytes()
        comparison=dict(bytes=len(before),identical=bool(before) and before==after,
            reference_sha256=hashlib.sha256(before).hexdigest(),candidate_sha256=hashlib.sha256(after).hexdigest())
        (a.output/'pixel-comparison.json').write_text(json.dumps(comparison,indent=2)+'\n')
        if not comparison['identical']:results[-1]['returncode']=1
    (a.output/'results.json').write_text(json.dumps(results,indent=2)+'\n')
    time.sleep(2)
    raise SystemExit(int(any(r['returncode'] for r in results)))
a.output.mkdir(parents=True,exist_ok=False);process=None
with PrivateAudio(a.output) as audio:
    env=audio.env
    for key in ('DISPLAY','WAYLAND_DISPLAY','GAMESCOPE_WAYLAND_DISPLAY'):env.pop(key,None)
    env.update(SDL_VIDEODRIVER='wayland',LD_LIBRARY_PATH=str(a.runtime/'lib/x86_64-linux-gnu')+':'+str(a.runtime/'lib'),
        XDG_DATA_DIRS=str(a.runtime/'share')+':/usr/local/share:/usr/share')
    env['PATH']=str(a.runtime/'games')+':'+env.get('PATH','')
    command=[str(a.runtime/'games/gamescope'),'--backend','headless','--expose-wayland','-w','3200','-h','2000','-r','120','--',
        sys.executable,str(Path(__file__).resolve()),'--child','--runtime',str(a.runtime),'--output',str(a.output)]
    if a.benchmark:command+=['--benchmark']
    if a.reference:command+=['--reference',str(a.reference.resolve())]
    if a.suite:command+=['--suite']
    if a.reverse:command+=['--reverse']
    try:
        with (a.output/'compositor.log').open('w') as log:
            process=subprocess.Popen(command,env=env,stdout=log,stderr=log,start_new_session=True)
            deadline=time.monotonic()+900
            while not (a.output/'results.json').exists() and process.poll() is None and time.monotonic()<deadline:time.sleep(.1)
            if not (a.output/'results.json').exists():raise RuntimeError('Haze fixture did not report; inspect compositor.log')
    finally:stop_owned(process)
results=json.loads((a.output/'results.json').read_text());print(json.dumps(results,indent=2))
raise SystemExit(int(any(r['returncode'] for r in results)))
