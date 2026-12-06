#!/usr/bin/env python3
"""Private legacy mission sweep via ordinary SDL key input and read-only state observation."""
import argparse,atexit,configparser,hashlib,json,os,select,shutil,struct,subprocess,sys,tempfile,time
from pathlib import Path
from private_audio import PrivateAudio
from observe_native import NativeObserver
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--shim',type=Path,required=True);p.add_argument('--tiers',default='1.4,2.1');p.add_argument('--missions',default='1');p.add_argument('--driver',choices=['mesa','nvidia'],default='mesa');p.add_argument('--seconds',type=float,default=10);p.add_argument('--resolution',default='640x480');p.add_argument('--binary',type=Path,default=ROOT/'build/gpolice-native');a=p.parse_args()
out=a.output.resolve()
if '.local' not in out.parts:p.error('disc-derived verification output must stay under a private .local directory')
out.mkdir(parents=True,exist_ok=False);records=[];exe=a.binary.resolve();sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
report={'binary_sha256':sha(exe),'snapshot_sha256':sha(ROOT/'local/original-v2.gpn'),'media':'PC OEM v1.19.2, original-v2.gpn and data-view-v2','measurement':'Presented frames between observed active gameplay samples, loading and captures excluded; normal game pacing retained.','driver_mode':a.driver,'records':records}
# ld.so splits LD_PRELOAD on spaces; use an owned, space-free temporary path.
shim_dir=tempfile.TemporaryDirectory(prefix='gpolice-tier-input-');atexit.register(shim_dir.cleanup)
shim=Path(shim_dir.name)/'input.so';shutil.copy2(a.shim.resolve(),shim)
display=None
if a.driver=='mesa':
 rd,wr=os.pipe();xlog=(out/'xvfb.log').open('w');server=subprocess.Popen(['Xvfb','-screen','0',a.resolution+'x24','-nolisten','tcp','-displayfd',str(wr)],pass_fds=(wr,),stdout=xlog,stderr=xlog);os.close(wr)
 def cleanup_display():
  if server.poll() is None:server.terminate();server.wait(timeout=10)
 atexit.register(cleanup_display)
 if not select.select([rd],[],[],10)[0]:raise RuntimeError('private Xvfb failed to start')
 display=':'+os.read(rd,32).decode().strip();os.close(rd)
 if display==':':raise RuntimeError('private Xvfb did not return a display')
missions=list(range(1,36))+list(range(37,48)) if a.missions=='all' else list(map(int,a.missions.split(',')))
for mission in missions:
 for tier in a.tiers.split(','):
  dest=out/f'mission{mission:02}-gl{tier}';dest.mkdir();(dest/'home').mkdir();(dest/'saves').mkdir();fifo=dest/'input';os.mkfifo(fifo);fd=os.open(fifo,os.O_RDWR|os.O_NONBLOCK)
  cfg=configparser.ConfigParser();cfg.optionxform=str;cfg.read(ROOT/'config/GPoliceLegacy.ini');width,height=a.resolution.split('x')
  for name,value in {'Native.OpenGLVersion':tier,'Display.ResolutionMode':'fixed','Display.Width':width,'Display.Height':height,'Display.Fullscreen':'false','Graphics.Haze':'atmospheric','Graphics.TextureFilteringMode':'trilinear','Graphics.FullDetail':'true','Camera.ViewDepth':'further','HUD.Style':'hd','Frontend.Style':'hd-4x3','Shadows.Setting':'0','Overlay.ShowFPS':'true','DebugKey.Levels':'38'}.items():
   sec,key=name.split('.');
   if sec not in cfg:cfg[sec]={}
   cfg[sec][key]=value
  config=dest/'private.ini'
  with config.open('w') as f:cfg.write(f)
  row={'mission':mission,'tier':tier,'config_sha256':sha(config),'actions':[],'states':[]};records.append(row)
  observer=None;game=None
  try:
   with PrivateAudio(dest/'audio') as audio:
    env=dict(audio.env,HOME=str(dest/'home'),XDG_CONFIG_HOME=str(dest/'home/config'),GP_NATIVE_CONFIG=str(config),GP_AUTOPLAY='1',GP_DEBUG_TOOLS_TRACE='1',SDL_VIDEODRIVER='offscreen',GP_TEST_INPUT=str(fifo),GP_TEST_OUTPUT=str(dest),LD_PRELOAD=str(shim))
    env.pop('DISPLAY',None)
    if a.driver=='mesa':env.update(DISPLAY=display,SDL_VIDEODRIVER='x11',__GLX_VENDOR_LIBRARY_NAME='mesa',LIBGL_ALWAYS_SOFTWARE='1',__EGL_VENDOR_LIBRARY_FILENAMES='/usr/share/glvnd/egl_vendor.d/50_mesa.json',MESA_GL_VERSION_OVERRIDE=tier,MESA_GLSL_VERSION_OVERRIDE='110' if tier=='1.4' else '120',MESA_EXTENSION_OVERRIDE='-GL_ARB_framebuffer_object -GL_EXT_framebuffer_object -GL_ARB_vertex_array_object')
    else:
     env.pop('LIBGL_ALWAYS_SOFTWARE',None);env['__EGL_VENDOR_LIBRARY_FILENAMES']='/usr/share/glvnd/egl_vendor.d/10_nvidia.json'
    row['environment']={k:env[k] for k in ['HOME','XDG_CONFIG_HOME','GP_NATIVE_CONFIG','SDL_VIDEODRIVER','MESA_GL_VERSION_OVERRIDE','MESA_GLSL_VERSION_OVERRIDE','MESA_EXTENSION_OVERRIDE'] if k in env}
    cmd=[str(exe),str(ROOT/'local/original-v2.gpn'),str(ROOT/'local/data-view-v2'),str(dest/'saves')];row['command']=cmd;start=time.monotonic()
    log=(dest/'run.log').open('w');game=subprocess.Popen(cmd,env=env,stdout=log,stderr=log);time.sleep(.3);observer=NativeObserver(game.pid,exe)
    # Read-only observation of the compiled debug-tools state. Its size and
    # offsets are checked against this source's x86-64 struct before use.
    symbols=[line.split() for line in subprocess.check_output(['nm','-S','--defined-only',str(exe)],text=True).splitlines()]
    candidates=[int(v[0],16) for v in symbols if len(v)==4 and v[3]=='s' and int(v[1],16)==460]
    bases=[int(v[0],16) for v in symbols if len(v)==4 and v[3]=='g_mem_base']
    if len(candidates)!=1 or len(bases)!=1:raise RuntimeError('ambiguous read-only debug state layout')
    debug_address=observer.pointer_address-bases[0]+candidates[0]

    def state():
     if game.poll() is not None:raise RuntimeError('game exited '+str(game.returncode))
     mem=struct.unpack('<Q',os.pread(observer.fd,8,observer.pointer_address))[0]
     if not mem:return {}
     def read(addr,fmt='<I'):return struct.unpack(fmt,os.pread(observer.fd,struct.calcsize(fmt),mem+addr))[0]
     debug=struct.unpack('<12I',os.pread(observer.fd,48,debug_address))
     return {'debug_page':debug[0],'front_ticks':debug[9],'front_seen':debug[11],'at':time.monotonic(),'menu':read(0x50535c),'menu_active':read(0x506c1c),'player':read(0x531314),'health':read(read(0x531314)+0x1f3,'<i') if read(0x531314) else None,'pause':read(0x532494),'sim':read(0x509e90),'mission':read(0x509e88,'<B'),'loading':read(0x5324ac)}
    def key(scan,hold=.14):
     row['actions'].append({'at':time.monotonic()-start,'scancode':scan,'hold':hold});os.write(fd,struct.pack('ii',scan,1));time.sleep(hold);os.write(fd,struct.pack('ii',scan,0));time.sleep(.18)
    # Wait for the actual main-menu input callback, not animation duration.
    # Intro Escape can also open Quit; the observed OEM quit descriptor selects
    # the default No with Enter. Never advance New Mission before selection.
    deadline=time.monotonic()+25;previous=state();last_input=0
    while time.monotonic()<deadline:
     time.sleep(.2);s=state();row['states'].append(s)
     if s.get('front_seen') and s.get('front_ticks')!=previous.get('front_ticks') and s.get('debug_page')==0 and s.get('menu_active')==0:break
     if time.monotonic()-last_input>1:
      if s.get('menu_active')==0x506b7a:key(40);last_input=time.monotonic()
      elif not s.get('menu_active'):key(41);last_input=time.monotonic()
     previous=s
    else:raise RuntimeError('main-menu input callback did not become ready')
    for attempt in range(10):
     key(15);time.sleep(.3)
     if state().get('debug_page')==2:break
    else:raise RuntimeError('mission selector did not open')
    os.write(fd,struct.pack('ii',-2,9));time.sleep(.3)
    target=mission-1 if mission<=35 else mission-2
    for _ in range(target//10):key(79) # Right advances ten rows
    for _ in range(target%10):key(81) # Down
    key(40);key(40) # select level; New Mission
    deadline=time.monotonic()+90;previous=state();s=previous
    while time.monotonic()<deadline:
     time.sleep(.3);s=state();row['states'].append(s)
     if s.get('player') and s.get('sim',0)>previous.get('sim',0) and not s.get('pause') and s.get('loading',0)&1 and not s.get('loading',0)&(32|0x0f00):break
     # Let in-engine cinematics finish; Enter would skip their transition.
     if not (s.get('player') and s.get('loading',0)&1):key(40)
     previous=s
    else:raise RuntimeError('active gameplay did not become ready')
    if not s.get('player') or s.get('mission')!=mission-1:raise RuntimeError('requested mission did not enter gameplay: '+str(s))
    os.write(fd,struct.pack('ii',-2,1));time.sleep(.5)
    begin=time.monotonic();row['gameplay_start']=begin;last=state();row['states'].append(last);play_states=[last]
    for scan in [26,7,9,4,44]: # thrust, right, fire, left, rise
     key(scan,max(.2,a.seconds/5-.18));sample=state();row['states'].append(sample);play_states.append(sample)
    end=time.monotonic();row['gameplay_end']=end
    row['continuous_active_gameplay']=all(v.get('player') and v.get('health',0)>0 and not v.get('pause') and v.get('loading',0)&1 and not v.get('loading',0)&(32|0x0f00) for v in play_states)
    row['simulation_advanced']=play_states[-1]['sim']>play_states[0]['sim']
    os.write(fd,struct.pack('ii',-2,2));time.sleep(.5);key(41);row['states'].append(state());key(40);time.sleep(.3);row['resume_state']=state()
    os.write(fd,struct.pack('ii',-1,0));game.wait(timeout=15);log.close();row['returncode']=game.returncode
    stamps=[float(x) for x in (dest/'presents.txt').read_text().splitlines()];stamps=[t for t in stamps if begin<=t<=end]
    intervals=sorted((b-a)*1000 for a,b in zip(stamps,stamps[1:]));row['performance']={'frames':len(stamps),'seconds':end-begin,'covered_seconds':stamps[-1]-stamps[0] if len(stamps)>1 else 0,'fps':(len(stamps)-1)/(stamps[-1]-stamps[0]) if len(stamps)>1 else 0,'median_ms':intervals[len(intervals)//2] if intervals else None,'p95_ms':intervals[int((len(intervals)-1)*.95)] if intervals else None}
    logtext=(dest/'run.log').read_text(errors='replace');row['pass']=game.returncode==0 and row['continuous_active_gameplay'] and row['resume_state'].get('pause')==0 and row['simulation_advanced'] and 'phase=game' in logtext and len(stamps)>10 and stamps[-1]>end-.5 and stamps[0]<begin+.5 and s['mission']==mission-1 and not any(x in logtext for x in ['legacy initialization:','Shader compilation failed','render failed'])
    row['graphics_log']=[line for line in logtext.splitlines() if line.startswith(('[native-render]','[graphics-context]','[legacy-haze]','[debug-tools]'))]
  except Exception as e:row['pass']=False;row['error']=str(e)
  finally:
   if observer:observer.close()
   if game and game.poll() is None:game.terminate();game.wait(timeout=10)
   os.close(fd)
  for f in dest.glob('*.ppm'):subprocess.run(['convert',str(f),str(f.with_suffix('.png'))],check=True)
  row['captures']={f.name:sha(f) for f in dest.glob('*.png')};(out/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(mission,tier,'PASS' if row['pass'] else 'FAIL',row.get('performance',row.get('error')),flush=True)
sys.exit(any(not r['pass'] for r in records))
