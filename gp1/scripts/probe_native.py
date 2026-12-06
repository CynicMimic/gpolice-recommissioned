#!/usr/bin/env python3
"""Bounded native GUI probe on an owned private X11 display with isolated audio.

Optional Escape input exercises the original intro-skip path. This is not an
acceptance test for gameplay/audio. Screenshots require manual visual review.
"""
from pathlib import Path
import argparse, ctypes, hashlib, json, os, re, select, shutil, signal, subprocess, time
from capture_dialog import stop_owned, SNAPSHOT_SHA256

root=Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument('snapshot',type=Path);ap.add_argument('data',type=Path)
ap.add_argument('--binary',type=Path,default=root/'build/gpolice-native',help='Native executable to test; defaults to the current build')
ap.add_argument('--xvfb',required=True,type=Path);ap.add_argument('--output',required=True,type=Path)
ap.add_argument('--seconds',type=float,default=10);ap.add_argument('--skip-intro',action='store_true')
ap.add_argument('--close-at',type=float,help='Send a real window-close request at this elapsed time on the owned private display')
ap.add_argument('--debugger',action='store_true');ap.add_argument('--trace',action='store_true')
ap.add_argument('--gdb-commands',type=Path,help='Optional debugger setup file, loaded before run; implies --debugger')
ap.add_argument('--audio',choices=['dummy','isolated'],default='dummy',help='Use a verified private silent PipeWire sink and record actual PCM with isolated')
ap.add_argument('--actions',type=Path,help='JSON list: at plus key, click:[x,y], move:[dx,dy], or button:1..5; optional hold except move')
ap.add_argument('--live-actions',type=Path,help='Optional append-only JSON action list, atomically replaced by the operator; new actions must be in the future')
ap.add_argument('--capture-at',action='append',type=float,default=[])
ap.add_argument('--observe-state',action='store_true',help='Read fixed native guest fields at screenshot times; never changes game state')
ap.add_argument('--observe-interval',type=float,help='Also stream read-only state at this interval in seconds (minimum 0.05); requires --observe-state')
ap.add_argument('--seed-saves',type=Path,help='Copy regular private files from a completed local probe into new saves; aliases rejected')
a=ap.parse_args()
a.binary=a.binary.resolve(strict=True)
if not a.binary.is_file() or not os.access(a.binary,os.X_OK):ap.error('native executable is not runnable')
if a.gdb_commands:a.debugger=True
if a.seconds<=1:ap.error('duration must exceed one second')
if a.close_at is not None and not 0<a.close_at<a.seconds:ap.error('--close-at must be inside the probe duration')
if a.observe_state and a.debugger:ap.error('read-only observation requires a direct child; do not combine with --debugger')
if a.observe_interval is not None and (not a.observe_state or not .05<=a.observe_interval<=a.seconds):ap.error('--observe-interval requires --observe-state and an interval from 0.05 to the probe duration')
if hashlib.sha256(a.snapshot.read_bytes()).hexdigest()!=SNAPSHOT_SHA256:ap.error('unsupported prepared state')
if not a.data.is_dir() or not a.xvfb.is_file():ap.error('data and Xvfb must exist')
if not shutil.which('import'):ap.error('ImageMagick import is required')
def action_events(actions, earliest=0):
 result=[]
 if not isinstance(actions,list):raise ValueError('Actions must be a JSON list')
 for action in actions:
  at=float(action['at']);hold=float(action.get('hold',.08))
  if 'move' in action:
   if not earliest<=at<a.seconds:raise ValueError('Motion must occur in the remaining probe duration')
   if 'hold' in action:raise ValueError('Relative motion is instantaneous; hold is not applicable')
  elif not earliest<=at<at+hold<a.seconds:raise ValueError('Actions must start and finish in the remaining probe duration')
  if sum(name in action for name in ('key','click','move','button'))!=1:raise ValueError('Each action needs exactly one of key/click/move/button')
  if 'click' in action and (len(action['click'])!=2 or not all(isinstance(v,int) and 0<=v<limit for v,limit in zip(action['click'],(1280,960)))):raise ValueError('Click outside private display')
  if 'move' in action and (len(action['move'])!=2 or not all(isinstance(v,int) and -32768<=v<=32767 for v in action['move'])):raise ValueError('Relative motion must contain two signed 16-bit counts')
  if 'button' in action and (not isinstance(action['button'],int) or not 1<=action['button']<=5):raise ValueError('Button must be 1..5')
  result.append((at,True,action))
  if 'move' not in action:result.append((at+hold,False,action))
 return result
actions=json.loads(a.actions.read_text()) if a.actions else []
live_actions=json.loads(a.live_actions.read_text()) if a.live_actions else []
events=action_events(actions)+action_events(live_actions)
events.sort(key=lambda event:event[0])
captures=sorted(set([min(2,a.seconds),a.seconds]+a.capture_at))
if any(not 0<t<=a.seconds for t in captures):ap.error('capture times must be within probe duration')
out=a.output.resolve();out.mkdir(parents=True,exist_ok=False);(out/'saves').mkdir()
seed_saves=None
if a.seed_saves:
 from private_saves import copy_private_saves
 seed_saves=copy_private_saves(a.seed_saves,out/'saves',root/'local')
 (out/'seed-saves.json').write_text(json.dumps(seed_saves,indent=2)+'\n')
x=ctypes.CDLL('libX11.so.6');xt=ctypes.CDLL('libXtst.so.6')
class XError(ctypes.Structure):
 _fields_=[('type',ctypes.c_int),('display',ctypes.c_void_p),('resource',ctypes.c_ulong),('serial',ctypes.c_ulong),('code',ctypes.c_ubyte),('request',ctypes.c_ubyte),('minor',ctypes.c_ubyte)]
class MessageData(ctypes.Union):
 _fields_=[('l',ctypes.c_long*5),('b',ctypes.c_char*20)]
class ClientMessage(ctypes.Structure):
 _fields_=[('type',ctypes.c_int),('serial',ctypes.c_ulong),('send_event',ctypes.c_int),('display',ctypes.c_void_p),('window',ctypes.c_ulong),('message_type',ctypes.c_ulong),('format',ctypes.c_int),('data',MessageData)]
class XEvent(ctypes.Union):
 _fields_=[('client',ClientMessage),('pad',ctypes.c_long*24)]
xerrors=[]
error_callback=ctypes.CFUNCTYPE(ctypes.c_int,ctypes.c_void_p,ctypes.POINTER(XError))
@error_callback
def record_xerror(display,event):
 xerrors.append({'code':event.contents.code,'request':event.contents.request})
 return 0
x.XSetErrorHandler.argtypes=[error_callback];x.XSetErrorHandler(record_xerror)
x.XSync.argtypes=[ctypes.c_void_p,ctypes.c_int]
x.XOpenDisplay.argtypes=[ctypes.c_char_p];x.XOpenDisplay.restype=ctypes.c_void_p
x.XFlush.argtypes=[ctypes.c_void_p];x.XCloseDisplay.argtypes=[ctypes.c_void_p]
x.XSetInputFocus.argtypes=[ctypes.c_void_p,ctypes.c_ulong,ctypes.c_int,ctypes.c_ulong]
x.XStringToKeysym.argtypes=[ctypes.c_char_p];x.XStringToKeysym.restype=ctypes.c_ulong
x.XInternAtom.argtypes=[ctypes.c_void_p,ctypes.c_char_p,ctypes.c_int];x.XInternAtom.restype=ctypes.c_ulong
x.XSendEvent.argtypes=[ctypes.c_void_p,ctypes.c_ulong,ctypes.c_int,ctypes.c_long,ctypes.POINTER(XEvent)]
x.XKeysymToKeycode.argtypes=[ctypes.c_void_p,ctypes.c_ulong];x.XKeysymToKeycode.restype=ctypes.c_uint
xt.XTestFakeKeyEvent.argtypes=[ctypes.c_void_p,ctypes.c_uint,ctypes.c_int,ctypes.c_ulong]
xt.XTestFakeMotionEvent.argtypes=[ctypes.c_void_p,ctypes.c_int,ctypes.c_int,ctypes.c_int,ctypes.c_ulong]
xt.XTestFakeRelativeMotionEvent.argtypes=[ctypes.c_void_p,ctypes.c_int,ctypes.c_int,ctypes.c_ulong]
xt.XTestFakeButtonEvent.argtypes=[ctypes.c_void_p,ctypes.c_uint,ctypes.c_int,ctypes.c_ulong]
r,w=os.pipe();server=game=None;display_connection=None;observer=None;audio=None;close_sent=False
report={'scope':'Private X11 probe; captures require review for gameplay acceptance', 'audio_mode':a.audio,'skip_intro_requested':a.skip_intro,
        'close_requested_at':a.close_at,
        'observe_interval':a.observe_interval,
        'seed_saves':seed_saves,
        'requested_actions':actions,'live_actions':live_actions,'delivered_events':[],
        'binary':str(a.binary),'binary_sha256':hashlib.sha256(a.binary.read_bytes()).hexdigest()}
try:
 with (out/'run.log').open('w') as log:
  server=subprocess.Popen([str(a.xvfb.resolve()),'-displayfd',str(w),'-screen','0','1280x960x24','-nolisten','tcp'],pass_fds=(w,),stdout=log,stderr=log)
  os.close(w);w=None
  if not select.select([r],[],[],10)[0]:raise RuntimeError('Xvfb did not become ready')
  number=os.read(r,100).decode().strip()
  if not number.isdigit():raise RuntimeError('invalid private display')
  display=':'+number;display_connection=x.XOpenDisplay(display.encode())
  if not display_connection:raise RuntimeError('cannot connect to private display')
  audio_env=os.environ
  if a.audio=='isolated':
   from private_audio import PrivateAudio
   pending_audio=PrivateAudio(out/'audio');pending_audio.__enter__();audio=pending_audio;audio_env=audio.env
  env=dict(audio_env,DISPLAY=display,SDL_VIDEODRIVER='x11',SDL_RENDER_DRIVER='software',SDL_AUDIODRIVER='pulseaudio' if audio else 'dummy',GP_AUTOPLAY='1',HLE_FILETRACE='1')
  for key in ('GP_HEADLESS','GP_TRACE','HLE_MSGTRACE'):env.pop(key,None)
  if a.trace:env.update(GP_TRACE='1',HLE_MSGTRACE='1')
  command=[str(a.binary),str(a.snapshot.resolve()),str(a.data.resolve()),str(out/'saves')]
  if a.debugger:
   command=['gdb','-q','-batch']+(['-x',str(a.gdb_commands.resolve())] if a.gdb_commands else [])+['-ex','run','-ex','bt','-ex','thread apply all bt 8']+sum((['-ex','p/x g_'+reg] for reg in ('eax','ebx','ecx','edx','esi','edi','ebp','esp')),[])+['--args']+command
  game=subprocess.Popen(command,env=env,stdout=log,stderr=log,start_new_session=True)
  if a.observe_state:
   from observe_native import NativeObserver
   observer=NativeObserver(game.pid);report['observations']=[]
  start=time.monotonic();last_live_check=0;next_observation=a.observe_interval;key=x.XKeysymToKeycode(display_connection,x.XStringToKeysym(b'Escape'));focused=False
  def observe(at):
   try:observation=dict(at=at,state=observer.read())
   except (OSError,ValueError) as error:observation=dict(at=at,error=str(error))
   report['observations'].append(observation)
   with (out/'observations.jsonl').open('a') as stream:stream.write(json.dumps(observation)+'\n')
  while game.poll() is None and time.monotonic()-start<a.seconds:
   elapsed=time.monotonic()-start
   if a.close_at is not None and elapsed>=a.close_at and not close_sent:
    tree=subprocess.check_output(['xwininfo','-display',display,'-root','-tree'],text=True)
    match=re.search(r'(0x[0-9a-f]+) "G-Police',tree)
    if match:
     window=int(match.group(1),16);event=XEvent()
     event.client.type=33;event.client.send_event=1;event.client.display=display_connection;event.client.window=window
     event.client.message_type=x.XInternAtom(display_connection,b'WM_PROTOCOLS',0);event.client.format=32
     event.client.data.l[0]=x.XInternAtom(display_connection,b'WM_DELETE_WINDOW',0)
     if not x.XSendEvent(display_connection,window,0,0,ctypes.byref(event)):raise RuntimeError('Window-close request was not sent')
     x.XFlush(display_connection);close_sent=True
     report['actual_window_close']={'at':elapsed,'window':window}
   if observer and next_observation is not None and elapsed>=next_observation:
    observe(elapsed)
    # Do not invent samples for missed intervals during captures or startup.
    next_observation=elapsed+a.observe_interval
   if a.live_actions and elapsed-last_live_check>=.1:
    incoming=json.loads(a.live_actions.read_text());last_live_check=elapsed
    if incoming[:len(live_actions)]!=live_actions:raise ValueError('Live actions must preserve the previously accepted prefix')
    additions=incoming[len(live_actions):]
    events.extend(action_events(additions,elapsed+.05));events.sort(key=lambda event:event[0])
    live_actions=incoming;report['live_actions']=live_actions
   if (a.skip_intro or actions or a.live_actions) and not focused:
    tree=subprocess.check_output(['xwininfo','-display',display,'-root','-tree'],text=True)
    match=re.search(r'(0x[0-9a-f]+) "G-Police',tree)
    if match:
     before=len(xerrors)
     x.XSetInputFocus(display_connection,int(match.group(1),16),1,0);x.XSync(display_connection,0)
     focused=len(xerrors)==before
   if focused and a.skip_intro and elapsed<1:
    xt.XTestFakeKeyEvent(display_connection,key,1,0);x.XFlush(display_connection);time.sleep(.025)
    xt.XTestFakeKeyEvent(display_connection,key,0,0);x.XFlush(display_connection)
   while events and events[0][0]<=elapsed:
    when,down,action=events.pop(0)
    if 'key' in action:
     code=x.XKeysymToKeycode(display_connection,x.XStringToKeysym(action['key'].encode()))
     if not code:raise RuntimeError('unknown key '+action['key'])
     xt.XTestFakeKeyEvent(display_connection,code,int(down),0)
    elif 'move' in action:
     xt.XTestFakeRelativeMotionEvent(display_connection,*action['move'],0)
    elif 'button' in action:
     xt.XTestFakeButtonEvent(display_connection,action['button'],int(down),0)
    else:
     if down:xt.XTestFakeMotionEvent(display_connection,0,*action['click'],0)
     xt.XTestFakeButtonEvent(display_connection,1,int(down),0)
    x.XFlush(display_connection);report['delivered_events'].append({'at':elapsed,'down':down,'action':action})
   while captures and captures[0]<=elapsed:
    deadline=captures.pop(0)
    if observer:
     observe(elapsed)
    subprocess.run(['import','-display',display,'-window','root',str(out/f'frame-{deadline:g}.png')],check=True,timeout=10)
    status=out/'status.tmp';status.write_text(json.dumps({'elapsed':time.monotonic()-start,'capture_at':deadline,'pid':game.pid})+'\n');status.replace(out/'status.json')
   time.sleep(.01)
  if game.poll() is None:
   for deadline in captures:
    if observer:observe(time.monotonic()-start)
    subprocess.run(['import','-display',display,'-window','root',str(out/f'frame-{deadline:g}.png')],check=True,timeout=10)
  report['focused']=focused
  if a.debugger and game.poll() is None:
   children=Path(f'/proc/{game.pid}/task/{game.pid}/children').read_text().split()
   for child in children:os.kill(int(child),signal.SIGINT)
   game.wait(5)
  report['returncode_before_cleanup']=game.poll();report['elapsed']=time.monotonic()-start
  report['debugger_exit_is_not_guest_exit']=a.debugger
finally:
 if observer:observer.close()
 report['cleanup_requested']=game is not None and game.poll() is None
 if game is not None and game.poll() is None:
  os.killpg(game.pid,signal.SIGTERM)
  try:game.wait(3)
  except subprocess.TimeoutExpired:
   os.killpg(game.pid,signal.SIGKILL);game.wait()
 report['returncode_after_cleanup']=game.poll() if game is not None else None
 if (out/'run.log').exists():
  text=(out/'run.log').read_text(errors='replace')
  report['crash_reports']=re.findall(r'pid=(\d+) signal=(\w+) number=(\d+)',text)
 if display_connection:x.XCloseDisplay(display_connection)
 stop_owned(server);os.close(r)
 if w is not None:os.close(w)
 if audio:
  audio.__exit__(None,None,None);report['audio_summary']=audio.summary
 report['x11_errors']=xerrors
 (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
