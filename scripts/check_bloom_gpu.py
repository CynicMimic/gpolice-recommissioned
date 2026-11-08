#!/usr/bin/env python3
"""Selective bloom GPU checks inside an owned headless display; never host input."""
from pathlib import Path
import argparse,hashlib,json,os,subprocess,sys,time
from private_audio import PrivateAudio
from probe_wayland import stop_owned
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--runtime',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
p.add_argument('--child',action='store_true')
a=p.parse_args();a.output=a.output.resolve();a.runtime=a.runtime.resolve()
if a.child:
    assert Path(os.environ['XDG_RUNTIME_DIR']).name.startswith('gpolice-private-audio-')
    os.environ['SDL_VIDEODRIVER']='x11'
    os.environ.setdefault('GP_HUD_TEST_PACK',str(ROOT/'assets/hud/GPoliceHUD.bin'))
    commands=[[str(ROOT/'build/bloom-pixels-test')],[str(ROOT/'build/hud-pixels-test')],[str(ROOT/'build/native-effect-key-pixels-test')]]
    results=[]
    for command in commands:
        digest=hashlib.sha256(Path(command[0]).read_bytes()).hexdigest()
        result=subprocess.run(command,capture_output=True,text=True,timeout=600)
        text=result.stdout+result.stderr;(a.output/f'run-{len(results)}.log').write_text(text)
        results.append(dict(command=command,returncode=result.returncode,binary_sha256=digest))
        if result.returncode:break
    if not any(r['returncode'] for r in results):
        for label,extra in [('smoke',{'GP_RENDER_SMOKE':'1'}),('direct',{'GP_RENDER_STREAM':'0','GP_RENDER_BATCH':'0'})]:
            command=[str(ROOT/'build/bloom-pixels-test')]
            result=subprocess.run(command,capture_output=True,text=True,timeout=600,env=dict(os.environ,**extra))
            (a.output/f'{label}.log').write_text(result.stdout+result.stderr)
            results.append(dict(command=command,variant=label,returncode=result.returncode,binary_sha256=hashlib.sha256(Path(command[0]).read_bytes()).hexdigest()))
    (a.output/'results.json').write_text(json.dumps(results,indent=2)+'\n')
    time.sleep(.2)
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
    try:
        with (a.output/'compositor.log').open('w') as log:
            process=subprocess.Popen(command,env=env,stdout=log,stderr=log,start_new_session=True)
            deadline=time.monotonic()+900
            while not (a.output/'results.json').exists() and process.poll() is None and time.monotonic()<deadline:time.sleep(.1)
            if not (a.output/'results.json').exists():raise RuntimeError('Bloom fixtures did not report; inspect compositor.log')
    finally:stop_owned(process)
results=json.loads((a.output/'results.json').read_text());print(json.dumps(results,indent=2))
raise SystemExit(int(any(r['returncode'] for r in results)))
