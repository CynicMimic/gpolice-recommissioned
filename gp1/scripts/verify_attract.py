#!/usr/bin/env python3
"""Privately observe menu-idle demos; optional selection changes a private snapshot only.

--driver x11 (default) runs software Mesa on a private Xvfb display and sends
the two intro Escapes through XTest, as in the 28 November checks. --driver
mesa and --driver nvidia run SDL offscreen with the process-local input shim
(tests/private_tier_input.c), which also timestamps every presented frame in
presents.txt. nvidia uses the hardware EGL vendor, giving a real GPU frame
rate. --cpus restricts only the game process, which lowers its frame rate.
"""
from pathlib import Path
import os,sys,subprocess,time,json,hashlib,select,signal,configparser,struct,argparse,tempfile,shutil
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from private_audio import PrivateAudio
from observe_native import NativeObserver
ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument('output');ap.add_argument('--collision',default='true');ap.add_argument('--seconds',type=float,default=155)
ap.add_argument('--binary',default=str(ROOT/'build/gpolice-native'));ap.add_argument('--demo',type=int,choices=range(1,6))
ap.add_argument('--driver',choices=('x11','mesa','nvidia'),default='x11')
ap.add_argument('--cpus',help='comma-separated CPU numbers for the game process only, e.g. 0')
ap.add_argument('--attract-log',action='store_true',help='set [Diagnostics] AttractLog = true; logs are written in the output directory')
a=ap.parse_args()
out=Path(a.output).resolve()
if not out.is_relative_to(ROOT/'.local'):ap.error('Private captures must be inside the active checkout .local directory')
out.mkdir(parents=True,exist_ok=False)
home=out/'home';home.mkdir();(out/'saves').mkdir()
os.environ.update(HOME=str(home),XDG_CONFIG_HOME=str(home/'config'),XDG_DATA_HOME=str(home/'data'))
cfg=configparser.ConfigParser();cfg.optionxform=str;cfg.read(ROOT/'config/GPoliceNative.ini')
cfg['Display'].update(ResolutionMode='fixed',Width='640',Height='480',OutputWidth='640',OutputHeight='480',GameWidth='640',GameHeight='480',Fullscreen='false',AspectRatio='4:3')
cfg['Graphics'].update(AntiAliasing='off',VSyncMode='off',BlurMode='off');cfg['CRT']={'Enabled':'false'};cfg['Shadows']['Setting']='0';cfg['Gameplay']['CivilianShipCollisions']=a.collision
if a.attract_log:cfg['Diagnostics']['AttractLog']='true'
config=out/'GPoliceNative.ini'
with config.open('w') as f:cfg.write(f)
snapshot=ROOT/'local/original-v2.gpn'
if a.demo:
 raw=bytearray(snapshot.read_bytes());struct.pack_into('<I',raw,32+0x505350-0x400000,a.demo-1)
 snapshot=out/'private.gpn';snapshot.write_bytes(raw)
cpus=sorted({int(c) for c in a.cpus.split(',')}) if a.cpus else None
processes=[];report={'binary_sha256':hashlib.sha256(Path(a.binary).read_bytes()).hexdigest(),'collision':a.collision,'first_demo':a.demo,'driver':a.driver,'game_cpus':cpus,'snapshot_sha256':hashlib.sha256(snapshot.read_bytes()).hexdigest(),'samples':[],
 'inputs':['x11: Escape twice, one second apart, two seconds after launch; offscreen: Escape every half second while a film is open or the menu is not idle, Enter on the Quit dialog, until 15 s of idle root menu with no film; then no input for the requested interval; '+('WM_DELETE_WINDOW' if a.driver=='x11' else 'SDL_QUIT')]}
def stop(p):
 if p and p.poll() is None:
  os.killpg(p.pid,signal.SIGTERM)
  try:p.wait(4)
  except subprocess.TimeoutExpired:os.killpg(p.pid,signal.SIGKILL);p.wait()
def sample(observer,elapsed):
 s=observer.read();base=struct.unpack('<Q',os.pread(observer.fd,8,observer.pointer_address))[0]
 word=lambda address:struct.unpack('<I',os.pread(observer.fd,4,base+address))[0]
 s['attract_index']=word(0x505350)
 s['collision_masks']=list(struct.unpack('<10I',os.pread(observer.fd,40,base+0x50a81c)))
 s['replay_flag']=word(0x509e64)
 # OEM 0x468586 sets replay-ended 0x5324b4 with exit code 12 (menu);
 # any other mission exit code would leave the attract path.
 s['replay_ended']=word(0x5324b4);s['mission_exit_code']=word(0x531940)
 # Shared OEM generator 0x469084 (seed*0x3039+1); the demo camera at 0x45889D also draws from it.
 s['random_seed']=word(0x50b034);s['demo_camera_time']=word(0x531954);s['demo_camera_mode']=word(0x531184)
 player=int(s.get('player_pointer_531314','0'),16)
 if player:
  s['throttle_demand_i16']=struct.unpack('<h',os.pread(observer.fd,2,base+player+0x17b))[0]
  s['throttle_state'],s['throttle_mode']=os.pread(observer.fd,2,base+player+0x17f)
  collider=word(player+0x34)
  if collider:s['last_contact_time'],s['repeat_contact_count']=struct.unpack('<II',os.pread(observer.fd,8,base+collider+0xc4))
 s['cursor']=word(0x5324b0)
 report['samples'].append({'at':elapsed,'state':s})
 with (out/'samples.jsonl').open('a') as f:f.write(json.dumps(report['samples'][-1])+'\n')
shim_dir=None
try:
 with PrivateAudio(out/'audio') as audio:
  env=dict(audio.env,SDL_AUDIODRIVER='pulseaudio',GP_AUTOPLAY='1',GP_ATTRACT_LOG_DIR=str(out),GP_BUILD_SHA256=report['binary_sha256']);env.pop('WAYLAND_DISPLAY',None)
  if a.driver=='x11':
   from Xlib import display,X,protocol,XK
   from Xlib.ext import xtest
   r,w=os.pipe();x=subprocess.Popen(['Xvfb','-displayfd',str(w),'-screen','0','640x480x24','-nolisten','tcp'],pass_fds=(w,),stdout=(out/'x.log').open('w'),stderr=subprocess.STDOUT,start_new_session=True);processes.append(x);os.close(w)
   assert select.select([r],[],[],10)[0];disp=':'+os.read(r,100).decode().strip();os.close(r)
   env.update(DISPLAY=disp,SDL_VIDEODRIVER='x11',LIBGL_ALWAYS_SOFTWARE='1')
  else:
   # ld.so splits LD_PRELOAD at spaces: build the shim in an owned space-free directory.
   shim_dir=tempfile.mkdtemp(prefix='gpolice-attract-input-');shim=Path(shim_dir)/'input.so'
   subprocess.run(['cc','-shared','-fPIC',str(ROOT/'tests/private_tier_input.c'),*subprocess.check_output(['sdl2-config','--cflags'],text=True).split(),'-o',str(shim),'-ldl','-lGL'],check=True)
   fifo=out/'input';os.mkfifo(fifo);fd=os.open(fifo,os.O_RDWR|os.O_NONBLOCK)
   env.update(SDL_VIDEODRIVER='offscreen',GP_TEST_INPUT=str(fifo),GP_TEST_OUTPUT=str(out),LD_PRELOAD=str(shim))
   env.pop('DISPLAY',None)
   if a.driver=='nvidia':env['__EGL_VENDOR_LIBRARY_FILENAMES']='/usr/share/glvnd/egl_vendor.d/10_nvidia.json';env.pop('LIBGL_ALWAYS_SOFTWARE',None)
   else:env.update(__EGL_VENDOR_LIBRARY_FILENAMES='/usr/share/glvnd/egl_vendor.d/50_mesa.json',LIBGL_ALWAYS_SOFTWARE='1')
   disp=None
  (out/'verification-start.json').write_text(json.dumps({'binary_sha256':report['binary_sha256'],'seconds':a.seconds,'collision':a.collision,'driver':a.driver,'game_cpus':cpus,'display':disp,'private_home':str(home),'config':str(config)},indent=2)+'\n')
  cmd=[a.binary,str(snapshot),str(ROOT/'local/data-view-v2'),str(out/'saves'),str(config)];report['command']=cmd
  p=subprocess.Popen(cmd,env=env,stdout=(out/'game.log').open('w'),stderr=subprocess.STDOUT,start_new_session=True,
                     preexec_fn=(lambda:os.sched_setaffinity(0,cpus)) if cpus else None);processes.append(p)
  time.sleep(2)
  if a.driver=='x11':
   def key(d,name):
    c=d.keysym_to_keycode(XK.string_to_keysym(name));xtest.fake_input(d,X.KeyPress,c);d.sync();time.sleep(.07);xtest.fake_input(d,X.KeyRelease,c);d.sync()
   def find(w):
    if w.get_wm_name()=='G-Police: Recommissioned':return w
    for child in w.query_tree().children:
     v=find(child)
     if v:return v
   d=display.Display(disp);win=find(d.screen().root);assert win
   win.set_input_focus(X.RevertToParent,X.CurrentTime);d.sync()
   for _ in range(2):key(d,'Escape');time.sleep(1)
  else:
   # Fast hardware can finish the intro before a second Escape, which then
   # opens the OEM Quit dialog (0x506b7a); its default No is chosen with Enter.
   # The root descriptor already reads idle while a startup film plays, so an
   # open film is taken from the player's own film log lines
   # (src/render/movie_frame.c prints "completed" for skipped films too).
   def press(scan):os.write(fd,struct.pack('ii',scan,1));time.sleep(.07);os.write(fd,struct.pack('ii',scan,0));report['inputs'].append({'at':time.monotonic(),'scancode':scan})
   def open_films():
    text=(out/'game.log').read_text(errors='replace')
    return text.count('[native-movie] original decoded')-text.count('[native-movie] completed ')
   watcher=NativeObserver(p.pid,a.binary);ready=0
   for _ in range(240):
    s=watcher.read()
    if s['menu_active_506c1c']=='0x506b7a':press(40);ready=0
    elif open_films()>0:press(41);ready=0
    elif s['menu_descriptor_506c18']=='0x506be7' and s['menu_active_506c1c']=='0x0':
     ready+=1
     if ready>=30:break  # 15 s of idle root menu with no film
    else:press(41);ready=0
    time.sleep(.5)
   else:raise RuntimeError('main menu did not become idle')
   watcher.close()
  observer=NativeObserver(p.pid,a.binary);start=time.monotonic();next_sample=0;next_capture=0
  while p.poll() is None and time.monotonic()-start<a.seconds:
   elapsed=time.monotonic()-start
   if elapsed>=next_sample:
    try:sample(observer,elapsed)
    except (OSError,ValueError) as e:report.setdefault('errors',[]).append(str(e))
    next_sample=elapsed+.2
   # The shim's glReadPixels capture leaves GL errors the OpenGL 3.2 renderer
   # treats as fatal, so offscreen modes record state and frame times only.
   if a.driver=='x11' and elapsed>=next_capture:
    subprocess.run(['import','-display',disp,'-window','root',str(out/f'frame-{int(elapsed):03d}.png')],check=True,timeout=10)
    next_capture=elapsed+10;print(f"Captured {elapsed:.1f}s",flush=True)
   time.sleep(.05)
  observer.close()
  if a.driver=='x11':
   win.send_event(protocol.event.ClientMessage(window=win,client_type=d.intern_atom('WM_PROTOCOLS'),data=(32,[d.intern_atom('WM_DELETE_WINDOW'),0,0,0,0])),event_mask=0);d.flush()
  else:os.write(fd,struct.pack('ii',-1,0))
  p.wait(15);report['exit']=p.returncode
  if a.driver=='x11':d.close()
  presents=out/'presents.txt'
  if presents.exists():
   stamps=[float(v) for v in presents.read_text().split()]
   gaps=sorted(b-a for a,b in zip(stamps,stamps[1:]))
   if gaps:report['presentation']={'frames':len(stamps),'mean_fps':(len(stamps)-1)/(stamps[-1]-stamps[0]),'median_ms':gaps[len(gaps)//2]*1000,'p95_ms':gaps[int((len(gaps)-1)*.95)]*1000}
  (out/'game-result.json').write_text(json.dumps(report,indent=2)+'\n')
 report['audio_cleanup']=audio.summary['cleanup']
finally:
 for p in reversed(processes):stop(p)
 if shim_dir:shutil.rmtree(shim_dir,ignore_errors=True)
 (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='samples'}))
