#!/usr/bin/env python3
"""Run stencil GL fixtures on an owned headless compositor, with no host window."""
import argparse, hashlib, json, os, subprocess, sys, time
from pathlib import Path
from private_audio import PrivateAudio
from probe_wayland import stop_owned
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--runtime',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
p.add_argument('--child',action='store_true')
p.add_argument('--benchmark',action='store_true')
p.add_argument('--moving',action='store_true')
p.add_argument('--feather-benchmark',action='store_true',help='Compare hard and feathered GPU shadows, alternating twice')
p.add_argument('--widths',type=int,nargs='+',help='Additional pixel correctness fixtures for custom widths (0..512); no timings')
a=p.parse_args();a.output=a.output.resolve();a.runtime=a.runtime.resolve()
if a.moving and not a.benchmark:p.error('--moving requires --benchmark')
if a.feather_benchmark and not a.benchmark:p.error('--feather-benchmark requires --benchmark')
if a.widths and (a.benchmark or any(n<0 or n>512 for n in a.widths)):p.error('--widths requires correctness mode and values 0..512')
if a.child:
    if not Path(os.environ['XDG_RUNTIME_DIR']).name.startswith('gpolice-private-audio-'):
        raise RuntimeError('Owned private runtime missing')
    os.environ['SDL_VIDEODRIVER']='x11'
    results=[]
    cases=([('stencil',0),('stencil',1)]*2 if a.feather_benchmark else
        [(v,1) for v in ('cpu','stencil','cpu','stencil')] if a.benchmark else
        [(n,f) for n in (0,2,4) for f in (0,1)])
    cases=[(n,f,None) for n,f in cases]
    if a.widths:cases += [(n,1,w) for n in (0,2,4) for w in a.widths]
    for samples,feather,width in cases:
        command=([str(ROOT/'build/shadow-gpu-benchmark'),samples,'2'] if a.benchmark else [str(ROOT/'build/native-shadow-stencil-test'),str(samples)])
        if a.moving:command+=['moving']
        if width is not None:command+=[str(width)]
        binary_hash=hashlib.sha256(Path(command[0]).read_bytes()).hexdigest()
        result=subprocess.run(command,capture_output=True,text=True,timeout=90,env=dict(os.environ,
            GP_SHADOW_FEATHER=str(feather),GP_SHADOW_BENCH_IMAGE=str(a.output/f'image-{len(results)}-{samples}.ppm'),
            GP_SHADOW_FIXTURE_IMAGE=str(a.output/f'image-{len(results)}-{samples}.ppm')))
        if hashlib.sha256(Path(command[0]).read_bytes()).hexdigest()!=binary_hash:
            raise RuntimeError('Fixture binary changed during execution; do not build while benchmarking')
        (a.output/f'pixels-{len(results)}-{samples}.log').write_text(result.stdout+result.stderr)
        results.append(dict(samples=samples,feather=feather,width=width,returncode=result.returncode,command=command,binary_sha256=binary_hash))
    (a.output/'pixels.json').write_text(json.dumps(results,indent=2)+'\n')
    time.sleep(10) # Parent terminates its owned group after collecting the result.
    sys.exit(0)
a.output.mkdir(parents=True,exist_ok=False)
process=None
with PrivateAudio(a.output) as audio:
    env=audio.env
    for key in ('DISPLAY','WAYLAND_DISPLAY','GAMESCOPE_WAYLAND_DISPLAY'):env.pop(key,None)
    env.update(SDL_VIDEODRIVER='wayland',LD_LIBRARY_PATH=str(a.runtime/'lib/x86_64-linux-gnu')+':'+str(a.runtime/'lib'),
        XDG_DATA_DIRS=str(a.runtime/'share')+':/usr/local/share:/usr/share')
    env['PATH']=str(a.runtime/'games')+':'+env.get('PATH','')
    command=[str(a.runtime/'games/gamescope'),'--backend','headless','--expose-wayland','-w','640','-h','480','--',
        sys.executable,str(Path(__file__).resolve()),'--child','--runtime',str(a.runtime),'--output',str(a.output)]
    if a.benchmark:command+=['--benchmark']
    if a.moving:command+=['--moving']
    if a.feather_benchmark:command+=['--feather-benchmark']
    if a.widths:command+=['--widths',*map(str,a.widths)]
    try:
        with (a.output/'compositor.log').open('w') as log:
            process=subprocess.Popen(command,env=env,stdout=log,stderr=log,start_new_session=True)
            deadline=time.monotonic()+400
            while not (a.output/'pixels.json').exists() and process.poll() is None and time.monotonic()<deadline:time.sleep(.1)
            if not (a.output/'pixels.json').exists():raise RuntimeError('GPU fixture failed to report; inspect compositor.log')
    finally:stop_owned(process)
results=json.loads((a.output/'pixels.json').read_text());print(json.dumps(results,indent=2))
if any(r['returncode'] for r in results):sys.exit(1)
