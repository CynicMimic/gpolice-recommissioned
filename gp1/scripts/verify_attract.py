#!/usr/bin/env python3
"""Privately observe menu-idle demos; optional selection changes a private snapshot only."""
from pathlib import Path
import os,sys,subprocess,time,json,hashlib,select,signal,configparser,struct,argparse
from Xlib import display,X,protocol,XK
from Xlib.ext import xtest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from private_audio import PrivateAudio
from observe_native import NativeObserver
ap=argparse.ArgumentParser();ap.add_argument('output');ap.add_argument('--collision',default='true');ap.add_argument('--seconds',type=float,default=155);ap.add_argument('--binary',default=str(ROOT/'build/gpolice-native'));ap.add_argument('--demo',type=int,choices=range(1,6));a=ap.parse_args()
out=Path(a.output).resolve()
if not out.is_relative_to(ROOT/'.local'):ap.error('Private captures must be inside the active checkout .local directory')
out.mkdir(parents=True,exist_ok=False)
home=out/'home';home.mkdir();(out/'saves').mkdir()
os.environ.update(HOME=str(home),XDG_CONFIG_HOME=str(home/'config'),XDG_DATA_HOME=str(home/'data'))
cfg=configparser.ConfigParser();cfg.optionxform=str;cfg.read(ROOT/'config/GPoliceNative.ini')
cfg['Display'].update(ResolutionMode='fixed',Width='640',Height='480',OutputWidth='640',OutputHeight='480',GameWidth='640',GameHeight='480',Fullscreen='false',AspectRatio='4:3')
cfg['Graphics'].update(AntiAliasing='off',VSyncMode='off');cfg['CRT']={'Enabled':'false'};cfg['Shadows']['Setting']='0';cfg['Gameplay']['CivilianShipCollisions']=a.collision
config=out/'GPoliceNative.ini'
with config.open('w') as f:cfg.write(f)
snapshot=ROOT/'local/original-v2.gpn'
if a.demo:
 raw=bytearray(snapshot.read_bytes());struct.pack_into('<I',raw,32+0x505350-0x400000,a.demo-1)
 snapshot=out/'private.gpn';snapshot.write_bytes(raw)
processes=[];report={'binary_sha256':hashlib.sha256(Path(a.binary).read_bytes()).hexdigest(),'collision':a.collision,'first_demo':a.demo,'snapshot_sha256':hashlib.sha256(snapshot.read_bytes()).hexdigest(),'samples':[],'inputs':['Focus owned private window; Escape twice, one second apart; no input for the requested interval; WM_DELETE_WINDOW']}
def stop(p):
 if p and p.poll() is None:
  os.killpg(p.pid,signal.SIGTERM)
  try:p.wait(4)
  except subprocess.TimeoutExpired:os.killpg(p.pid,signal.SIGKILL);p.wait()
def key(d,name):
 c=d.keysym_to_keycode(XK.string_to_keysym(name));xtest.fake_input(d,X.KeyPress,c);d.sync();time.sleep(.07);xtest.fake_input(d,X.KeyRelease,c);d.sync()
def find(w):
 if w.get_wm_name()=='G-Police: Recommissioned':return w
 for child in w.query_tree().children:
  v=find(child)
  if v:return v
try:
 r,w=os.pipe();x=subprocess.Popen(['Xvfb','-displayfd',str(w),'-screen','0','640x480x24','-nolisten','tcp'],pass_fds=(w,),stdout=(out/'x.log').open('w'),stderr=subprocess.STDOUT,start_new_session=True);processes.append(x);os.close(w)
 assert select.select([r],[],[],10)[0];disp=':'+os.read(r,100).decode().strip();os.close(r)
 with PrivateAudio(out/'audio') as audio:
  env=dict(audio.env,DISPLAY=disp,SDL_VIDEODRIVER='x11',SDL_AUDIODRIVER='pulseaudio',LIBGL_ALWAYS_SOFTWARE='1',GP_AUTOPLAY='1');env.pop('WAYLAND_DISPLAY',None)
  (out/'verification-start.json').write_text(json.dumps({'binary_sha256':report['binary_sha256'],'seconds':a.seconds,'collision':a.collision,'display':disp,'private_home':str(home),'config':str(config)},indent=2)+'\n')
  cmd=[a.binary,str(snapshot),str(ROOT/'local/data-view-v2'),str(out/'saves'),str(config)];report['command']=cmd
  p=subprocess.Popen(cmd,env=env,stdout=(out/'game.log').open('w'),stderr=subprocess.STDOUT,start_new_session=True);processes.append(p)
  d=display.Display(disp);time.sleep(2);win=find(d.screen().root);assert win
  win.set_input_focus(X.RevertToParent,X.CurrentTime);d.sync()
  for _ in range(2):key(d,'Escape');time.sleep(1)
  observer=NativeObserver(p.pid,a.binary);start=time.monotonic();next_sample=0;next_capture=0
  while p.poll() is None and time.monotonic()-start<a.seconds:
   elapsed=time.monotonic()-start
   if elapsed>=next_sample:
    try:
     s=observer.read();base=struct.unpack('<Q',os.pread(observer.fd,8,observer.pointer_address))[0]
     s['attract_index']=struct.unpack('<I',os.pread(observer.fd,4,base+0x505350))[0]
     s['collision_masks']=list(struct.unpack('<10I',os.pread(observer.fd,40,base+0x50a81c)))
     s['replay_flag']=struct.unpack('<I',os.pread(observer.fd,4,base+0x509e64))[0]
     player=int(s.get('player_pointer_531314','0'),16)
     if player:
      s['throttle_demand_i16']=struct.unpack('<h',os.pread(observer.fd,2,base+player+0x17b))[0]
      s['throttle_state'],s['throttle_mode']=os.pread(observer.fd,2,base+player+0x17f)
      collider=struct.unpack('<I',os.pread(observer.fd,4,base+player+0x34))[0]
      if collider:s['last_contact_time'],s['repeat_contact_count']=struct.unpack('<II',os.pread(observer.fd,8,base+collider+0xc4))
     s['cursor']=struct.unpack('<I',os.pread(observer.fd,4,base+0x5324b0))[0]
     report['samples'].append({'at':elapsed,'state':s})
     with (out/'samples.jsonl').open('a') as f:f.write(json.dumps(report['samples'][-1])+'\n')
    except (OSError,ValueError) as e:report.setdefault('errors',[]).append(str(e))
    next_sample=elapsed+.2
   if elapsed>=next_capture:
    subprocess.run(['import','-display',disp,'-window','root',str(out/f'frame-{int(elapsed):03d}.png')],check=True,timeout=10);next_capture=elapsed+10;print(f"Captured {elapsed:.1f}s",flush=True)
   time.sleep(.05)
  observer.close();win.send_event(protocol.event.ClientMessage(window=win,client_type=d.intern_atom('WM_PROTOCOLS'),data=(32,[d.intern_atom('WM_DELETE_WINDOW'),0,0,0,0])),event_mask=0);d.flush();p.wait(15);report['exit']=p.returncode;d.close()
  (out/'game-result.json').write_text(json.dumps(report,indent=2)+'\n')
 report['audio_cleanup']=audio.summary['cleanup']
finally:
 for p in reversed(processes):stop(p)
 (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='samples'}))
