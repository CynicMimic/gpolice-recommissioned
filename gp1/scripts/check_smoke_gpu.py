#!/usr/bin/env python3
"""Run smoke GL fixtures on an owned headless compositor, with no host window."""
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
p.add_argument('--suite',action='store_true')
a=p.parse_args();a.output=a.output.resolve();a.runtime=a.runtime.resolve()

if a.child:
    if not Path(os.environ['XDG_RUNTIME_DIR']).name.startswith('gpolice-private-audio-'):
        raise RuntimeError('Owned private runtime missing')
    os.environ['SDL_VIDEODRIVER']='x11'
    results=[]
    commands=([['ctest','--test-dir',str(ROOT/'build'),'--output-on-failure','-j','4']] if a.suite else
        [[str(ROOT/'build/native-smoke-pixels-test'),str(mode)]+(['benchmark'] if a.benchmark else []) for mode in (0,2,4,'smaa')])
    for command in commands:
        binary_hash=hashlib.sha256(Path(command[0]).read_bytes()).hexdigest() if not a.suite else None
        result=subprocess.run(command,capture_output=True,text=True,timeout=600,env=dict(os.environ,
            ASAN_OPTIONS='detect_leaks=0:abort_on_error=1',UBSAN_OPTIONS='halt_on_error=1:print_stacktrace=1'))
        if not a.suite and hashlib.sha256(Path(command[0]).read_bytes()).hexdigest()!=binary_hash:
            raise RuntimeError('Fixture binary changed during execution; do not build while benchmarking')
        (a.output/f'run-{len(results)}.log').write_text(result.stdout+result.stderr)
        results.append(dict(returncode=result.returncode,command=command,binary_sha256=binary_hash))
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
    if a.suite:command+=['--suite']
    try:
        with (a.output/'compositor.log').open('w') as log:
            process=subprocess.Popen(command,env=env,stdout=log,stderr=log,start_new_session=True)
            deadline=time.monotonic()+700
            while not (a.output/'pixels.json').exists() and process.poll() is None and time.monotonic()<deadline:time.sleep(.1)
            if not (a.output/'pixels.json').exists():raise RuntimeError('GPU fixture failed to report; inspect compositor.log')
    finally:stop_owned(process)
results=json.loads((a.output/'pixels.json').read_text());print(json.dumps(results,indent=2))
if any(r['returncode'] for r in results):sys.exit(1)
