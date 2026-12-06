#!/usr/bin/env python3
"""Compare bounded legacy arrays to retained immediate rendering, with private state."""
import argparse,hashlib,json,os,re,subprocess
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--probe',type=Path,required=True)
p.add_argument('--output',type=Path,required=True);p.add_argument('--driver',choices=['mesa','nvidia'],default='mesa');p.add_argument('--samples',choices=['0','2','4'],default='0');a=p.parse_args()
out=a.output.resolve();build=a.build_dir.resolve();probe=a.probe.resolve()
if '.local' not in out.parts:p.error('use a fresh private .local output directory')
if ' ' in str(probe):p.error('the preload library needs a space-free absolute path')
out.mkdir(parents=True,exist_ok=False);sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
records=[];report={'driver':a.driver,'samples':a.samples,'probe_sha256':sha(probe),'records':records}
for mode in ['native','indexed','fallback']:
 for name,target in [('boundaries','legacy-submission-test'),('filters','legacy-render-test')]:
  dest=out/(mode+'-'+name);dest.mkdir();home=dest/'home';home.mkdir()
  env=dict(os.environ,HOME=str(home),XDG_CONFIG_HOME=str(home/'config'),SDL_AUDIODRIVER='dummy',LP_NUM_THREADS='2',LD_PRELOAD=str(probe))
  for key in ['GP_TEST_NVIDIA_VENDOR','GP_TEST_DRAW_ARRAYS','GP_TEST_NO_RANGE']:env.pop(key,None)
  if name=='boundaries':env['GP_TEST_SAMPLES']=a.samples
  if mode!='native':env['GP_TEST_NVIDIA_VENDOR']='1'
  if mode=='fallback':env['GP_TEST_NO_RANGE']='1'
  if a.driver=='mesa':env.update(SDL_VIDEODRIVER='x11',LIBGL_ALWAYS_SOFTWARE='1',__GLX_VENDOR_LIBRARY_NAME='mesa',MESA_GL_VERSION_OVERRIDE='1.4',MESA_GLSL_VERSION_OVERRIDE='110',MESA_EXTENSION_OVERRIDE='-GL_ARB_vertex_buffer_object -GL_ARB_framebuffer_object -GL_ARB_vertex_array_object')
  else:
   env.update(SDL_VIDEODRIVER='offscreen',__EGL_VENDOR_LIBRARY_FILENAMES='/usr/share/glvnd/egl_vendor.d/10_nvidia.json');env.pop('LIBGL_ALWAYS_SOFTWARE',None)
   env['GP_TEST_GL_VERSION']='1.4'
  cmd=[str(build/target)]+([str(dest)] if name=='boundaries' else [])
  # Keep preload on the fixture only, not the Xvfb launcher or its utilities.
  launch_env=env.copy();launch_env.pop('LD_PRELOAD')
  cmd=['env','LD_PRELOAD='+str(probe),*cmd]
  if a.driver=='mesa':cmd=['xvfb-run','-a','-s','-screen 0 640x480x24',*cmd]
  r=subprocess.run(cmd,env=launch_env,capture_output=True,text=True,timeout=120)
  (dest/'stdout.txt').write_text(r.stdout);(dest/'stderr.txt').write_text(r.stderr)
  log=r.stdout+r.stderr;m=re.search(r'\[array-probe\] calls=(\d+) largest=(\d+) bad=(\d+)',log)
  active=mode=='indexed' or (mode=='native' and a.driver=='nvidia')
  good=r.returncode==0 and m is not None and int(m[3])==0 and (int(m[1])>0)==active
  if name=='boundaries' and active:good=good and int(m[2])==4092
  record={'name':mode+'-'+name,'command':cmd,'binary_sha256':sha(build/target),'returncode':r.returncode,'pass':good,'probe':m.group(0) if m else None,'captures':{f.name:sha(f) for f in dest.glob('*.ppm')}}
  records.append(record);(out/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(record['name'],good,record['probe'],flush=True)
reference=next(r['captures'] for r in records if r['name']=='fallback-boundaries')
report['identical_boundaries']=len(reference)==42 and all(r['captures']==reference for r in records if r['name'].endswith('-boundaries'))
(out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
raise SystemExit(not report['identical_boundaries'] or any(not r['pass'] for r in records))
