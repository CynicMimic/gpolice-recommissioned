#!/usr/bin/env python3
"""Bounded native Wayland capture in a private headless Gamescope compositor.

The game uses the verified PrivateAudio null sink. No normal launcher, host
window, display mode or host audio route is used. All evidence is kept in a new
output directory. This does not certify the visible GNOME desktop backend.
"""
from pathlib import Path
import argparse
import contextlib
import hashlib
import json
import math
import os
import re
import signal
import subprocess
import sys
import time
from private_audio import PrivateAudio
from capture_dialog import SNAPSHOT_SHA256

ROOT=Path(__file__).resolve().parents[1]

def action_arguments(action):
    """Convert one bounded action to the confined EI helper's arguments."""
    hold=action.get('hold',.06)
    if not isinstance(hold,(int,float)) or not .01<=hold<=2:raise ValueError('invalid hold')
    kinds=[key for key in ('keycode','move','absolute','click','button') if key in action]
    if len(kinds)!=1:raise ValueError('exactly one input kind required')
    kind=kinds[0];value=action[kind];duration=str(round(hold*1000))
    if kind in ('keycode','button'):
        if not isinstance(value,int) or not 1<=value<=(767 if kind=='keycode' else 3):raise ValueError('invalid key/button')
        return ([str(value),duration] if kind=='keycode' else ['--button',str(value),duration])
    if not isinstance(value,list) or len(value)!=2 or any(not isinstance(v,(int,float)) or not math.isfinite(v) or not (-16384 if kind=='move' else 0)<=v<=16384 for v in value):raise ValueError('invalid pointer coordinates')
    return ['--'+kind,*map(str,value)]+([duration] if kind=='click' else [])

def stop_owned(process):
    if process is None:return
    with contextlib.suppress(ProcessLookupError):os.killpg(process.pid,signal.SIGTERM)
    try:process.wait(3)
    except subprocess.TimeoutExpired:
        with contextlib.suppress(ProcessLookupError):os.killpg(process.pid,signal.SIGKILL)
        process.wait(3)
    with contextlib.suppress(ProcessLookupError):os.killpg(process.pid,signal.SIGKILL)

def child(args):
    runtime=Path(os.environ['XDG_RUNTIME_DIR']).resolve()
    display=os.environ.get('WAYLAND_DISPLAY','')
    if not runtime.name.startswith('gpolice-private-audio-') or not display:
        raise RuntimeError('Refusing game launch without the owned private Wayland/audio environment')
    socket=Path(display) if Path(display).is_absolute() else runtime/display
    if socket.parent!=runtime or not socket.is_socket():raise RuntimeError('Wayland socket is not in the owned private runtime')
    if os.environ.get('SDL_AUDIODRIVER')!='pulseaudio' or os.environ.get('PULSE_SINK')!='silent-test':
        raise RuntimeError('Private audio environment missing')
    # The parent cleared DISPLAY before starting Gamescope. A new DISPLAY in
    # this child therefore came from the owned compositor's Xwayland server.
    if args.video=='x11':
        display=os.environ.get('DISPLAY','')
        if not re.fullmatch(r':[0-9]+(?:\.[0-9]+)?',display):
            raise RuntimeError('Private Gamescope Xwayland DISPLAY missing')
        os.environ['SDL_VIDEODRIVER']='x11'
    else:
        os.environ['SDL_VIDEODRIVER']='wayland'
        os.environ.pop('DISPLAY',None)
    if args.protocol_log:os.environ['WAYLAND_DEBUG']='client'
    values={key:os.environ.get(key) for key in ('XDG_RUNTIME_DIR','WAYLAND_DISPLAY','GAMESCOPE_WAYLAND_DISPLAY','DISPLAY','SDL_VIDEODRIVER','SDL_RENDER_DRIVER','SDL_AUDIODRIVER','PULSE_SERVER','PULSE_SINK')}
    values['pid']=os.getpid();values['wayland_socket']=str(socket)
    values['input_socket']=str(socket)+'-ei'
    binary=args.binary if args.binary else ROOT/'build/gpolice-native'
    # Hash and execute the same open file, even if a concurrent rebuild replaces
    # the pathname while Gamescope is starting its client.
    with binary.open('rb') as executable:
        digest=hashlib.sha256()
        while chunk:=executable.read(1024*1024):digest.update(chunk)
        info=os.fstat(executable.fileno())
        values.update(binary_sha256=digest.hexdigest(),binary_device=info.st_dev,binary_inode=info.st_ino)
        (args.output/'child-environment.json').write_text(json.dumps(values,indent=2)+'\n')
        os.execve(executable.fileno(),[str(binary),str(args.snapshot),str(args.data),str(args.output/'saves')],os.environ)

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('snapshot',type=Path);ap.add_argument('data',type=Path)
    ap.add_argument('--runtime',required=True,type=Path,help='Existing Gamescope usr runtime directory')
    ap.add_argument('--output',required=True,type=Path)
    ap.add_argument('--seconds',type=float,default=5)
    ap.add_argument('--width',type=int,default=1280,help='Private compositor width')
    ap.add_argument('--height',type=int,default=960,help='Private compositor height')
    ap.add_argument('--refresh',type=int,default=60,help='Private compositor refresh rate, 24..240 Hz')
    ap.add_argument('--autoplay',action='store_true')
    ap.add_argument('--stack',action='store_true',help='Capture read-only debugger stacks of the owned native child after the frame')
    ap.add_argument('--renderer',choices=['software','default'],default='software')
    ap.add_argument('--video',choices=['wayland','x11'],default='wayland',help='Client backend inside the owned Gamescope compositor')
    ap.add_argument('--binary',type=Path,help='Alternate native executable, pinned by open file descriptor and hash')
    ap.add_argument('--actions',type=Path,help='JSON list: at seconds; keycode, move [dx,dy], absolute [x,y], click [x,y], or button 1..3; optional hold seconds')
    ap.add_argument('--input-helper',type=Path,help='Built scripts/private_wayland_input.c; required for actions')
    ap.add_argument('--capture-at',default='',help='Comma-separated intermediate capture times in seconds')
    ap.add_argument('--observe-state',action='store_true',help='Read diagnostic fields from the owned process, without guest writes')
    ap.add_argument('--sample-functions',action='store_true',help='Poll original guest entry from the owned process; read-only, no debugger attach')
    ap.add_argument('--sample-after',type=float,default=30,help='Seconds after native readiness before function polling starts (default: 30)')
    ap.add_argument('--seed-saves',type=Path,help='Copy a completed private native save overlay before launch')
    ap.add_argument('--protocol-log',action='store_true',help='Log the private native client Wayland protocol, including cursor visibility requests')
    ap.add_argument('--child',action='store_true',help=argparse.SUPPRESS)
    args=ap.parse_args()
    for name in ('snapshot','data','runtime','output'):setattr(args,name,getattr(args,name).resolve())
    if args.binary:args.binary=args.binary.resolve()
    if args.child:child(args);return
    binary_path=args.binary or ROOT/'build/gpolice-native'
    if not 1<=args.seconds<=600:ap.error('duration must be 1..600 seconds')
    if args.sample_functions and (not math.isfinite(args.sample_after) or not 0<=args.sample_after<args.seconds):
        ap.error('function sample start must be inside the bounded duration')
    if not 24<=args.refresh<=240:ap.error('private refresh rate out of bounds')
    if not 320<=args.width<=8192 or not 200<=args.height<=8192:
        ap.error('private compositor dimensions out of bounds')
    captures=sorted(set(float(value) for value in args.capture_at.split(',') if value))
    if any(not 0<value<args.seconds for value in captures):ap.error('capture times must be inside the duration')
    actions=json.loads(args.actions.read_text()) if args.actions else []
    if not isinstance(actions,list):ap.error('actions must be a list')
    for action in actions:
        try:
            action_arguments(action)
            if not 0<=action['at']<action['at']+action.get('hold',.06)<args.seconds:raise ValueError('invalid action time')
        except (KeyError,TypeError,ValueError) as error:ap.error(str(error))
    actions.sort(key=lambda item:item['at'])
    if actions and (not args.input_helper or not args.input_helper.is_file()):ap.error('input helper is required for actions')
    if args.input_helper:args.input_helper=args.input_helper.resolve()
    if hashlib.sha256(args.snapshot.read_bytes()).hexdigest()!=SNAPSHOT_SHA256:ap.error('Unsupported prepared original state')
    if not args.data.is_dir():ap.error('Asset directory missing')
    if args.binary and (not args.binary.is_file() or not os.access(args.binary,os.X_OK)):
        ap.error('Alternate native executable missing or not executable')
    compositor=args.runtime/'games/gamescope';control=args.runtime/'games/gamescopectl'
    if not compositor.is_file() or not control.is_file():ap.error('Existing Gamescope runtime is incomplete')
    args.output.mkdir(parents=True,exist_ok=False);(args.output/'saves').mkdir()
    if args.seed_saves:
        from private_saves import copy_private_saves
        seed=copy_private_saves(args.seed_saves,args.output/'saves',ROOT/'local')
        (args.output/'seed-saves.json').write_text(json.dumps(seed,indent=2)+'\n')
    report={'scope':'Native SDL Wayland in private headless Gamescope; isolated null-sink audio; bounded evidence only, no visible desktop acceptance',
            'snapshot_sha256':SNAPSHOT_SHA256,
            'compositor_sha256':hashlib.sha256(compositor.read_bytes()).hexdigest(),'autoplay':args.autoplay,'requested_renderer':args.renderer,
            'private_compositor_dimensions':[args.width,args.height], 'private_compositor_refresh_hz':args.refresh,
            'client_video':args.video,'client_binary':str(args.binary or ROOT/'build/gpolice-native')}
    report.update(requested_actions=actions,delivered_actions=[],frames=[],observations=[])
    process=None;sampler=None
    def finish_compositor():
        nonlocal process
        stop_owned(process);process=None
    try:
        with contextlib.ExitStack() as resources:
            audio=resources.enter_context(PrivateAudio(args.output))
            resources.callback(finish_compositor)
            env=audio.env
            for key in ('DISPLAY','WAYLAND_DISPLAY','GAMESCOPE_WAYLAND_DISPLAY','GP_HEADLESS','GP_AUTOPLAY','GP_TRACE','SDL_RENDER_DRIVER'):
                env.pop(key,None)
            env.update(SDL_VIDEODRIVER='wayland',HLE_FILETRACE='1')
            if args.renderer=='software':env['SDL_RENDER_DRIVER']='software'
            if args.autoplay:env['GP_AUTOPLAY']='1'
            env['PATH']=str(args.runtime/'games')+':'+env.get('PATH','')
            env['LD_LIBRARY_PATH']=str(args.runtime/'lib/x86_64-linux-gnu')+':'+str(args.runtime/'lib')+(':'+env['LD_LIBRARY_PATH'] if env.get('LD_LIBRARY_PATH') else '')
            env['XDG_DATA_DIRS']=str(args.runtime/'share')+':'+env.get('XDG_DATA_DIRS','/usr/local/share:/usr/share')
            command=[str(compositor),'--backend','headless','--expose-wayland','-w',str(args.width),'-h',str(args.height),'-W',str(args.width),'-H',str(args.height),'-r',str(args.refresh),'-S','fit','-F','nearest','--force-composition','--',sys.executable,str(Path(__file__).resolve()),str(args.snapshot),str(args.data),'--runtime',str(args.runtime),'--output',str(args.output),'--video',args.video,'--child']
            if args.binary:command+=['--binary',str(args.binary)]
            if args.protocol_log:command.append('--protocol-log')
            report['command']=command
            with (args.output/'run.log').open('x') as log:
                process=subprocess.Popen(command,env=env,stdout=log,stderr=log,stdin=subprocess.DEVNULL,start_new_session=True)
                start=time.monotonic();deadline=start+10
                child_env=args.output/'child-environment.json'
                while not child_env.exists() and process.poll() is None and time.monotonic()<deadline:time.sleep(.05)
                if not child_env.exists():raise RuntimeError('Compositor did not establish the private native child; inspect run.log')
                values=json.loads(child_env.read_text());report['child_environment']=values
                report['binary_sha256']=values['binary_sha256']
                capture_env=dict(env,WAYLAND_DISPLAY=values['WAYLAND_DISPLAY'],GAMESCOPE_WAYLAND_DISPLAY=values.get('GAMESCOPE_WAYLAND_DISPLAY') or values['WAYLAND_DISPLAY'])
                observer=None
                if args.observe_state or args.sample_functions:
                    from observe_native import NativeObserver,FunctionSampler
                    deadline=time.monotonic()+2
                    while Path(f"/proc/{values['pid']}/exe").resolve()!=binary_path and time.monotonic()<deadline:time.sleep(.01)
                    native_info=Path(f"/proc/{values['pid']}/exe").stat()
                    if (native_info.st_dev,native_info.st_ino)!=(values['binary_device'],values['binary_inode']):
                        raise RuntimeError('Owned child is not the hashed native executable')
                    observer=resources.enter_context(NativeObserver(values['pid'],binary_path))
                ready=time.monotonic();until=ready+args.seconds;next_action=0
                if args.sample_functions:
                    if not {'g_cur_func','g_nrng'}<=observer.symbol_addresses.keys():
                        raise RuntimeError('Native function sampling symbols are missing')
                    sampler=FunctionSampler(observer,ready+args.sample_after,until).start()
                    resources.callback(sampler.stop)
                def capture_frame(at,label):
                    item={'at':at,'actual_at':time.monotonic()-ready}
                    if args.observe_state:
                        observation={'at':at,'actual_at':item['actual_at'],'state':observer.read()}
                        report['observations'].append(observation)
                        with (args.output/'observations.jsonl').open('a') as stream:stream.write(json.dumps(observation)+'\n')
                    frame=args.output/(args.output.name+'-'+label+'.png')
                    item['frame_file']=str(frame)
                    capture=subprocess.run([str(control),'screenshot',str(frame)],env=capture_env,capture_output=True,text=True,timeout=5)
                    (args.output/(label+'-capture.log')).write_text(capture.stdout+capture.stderr)
                    item['capture_returncode']=capture.returncode
                    deadline=time.monotonic()+2;frame_bytes=b''
                    while time.monotonic()<deadline:
                        if frame.exists():frame_bytes=frame.read_bytes()
                        if frame_bytes.startswith(b'\x89PNG\r\n\x1a\n') and frame_bytes.endswith(b'\0\0\0\0IEND\xaeB`\x82'):break
                        time.sleep(.05)
                    item['capture_exists']=frame.exists()
                    item['capture_complete']=frame_bytes.startswith(b'\x89PNG\r\n\x1a\n') and frame_bytes.endswith(b'\0\0\0\0IEND\xaeB`\x82')
                    if item['capture_complete']:item['frame_sha256']=hashlib.sha256(frame_bytes).hexdigest()
                    report['frames'].append(item)
                    (args.output/'status.json').write_text(json.dumps({'capture':item,'observation':report['observations'][-1] if args.observe_state else None},indent=2)+'\n')
                    return item
                while process.poll() is None and time.monotonic()<until:
                    if next_action<len(actions) and time.monotonic()-ready>=actions[next_action]['at']:
                        action=actions[next_action]
                        delivered=subprocess.run([str(args.input_helper),values['input_socket'],*action_arguments(action)],env=env,capture_output=True,text=True,timeout=4)
                        report['delivered_actions'].append(dict(action,delivered_at=time.monotonic()-ready,returncode=delivered.returncode,log=delivered.stdout+delivered.stderr))
                        if delivered.returncode:raise RuntimeError('Private input failed')
                        next_action+=1
                    while captures and time.monotonic()-ready>=captures[0]:
                        when=captures.pop(0);capture_frame(when,f'frame-{when:g}')
                    time.sleep(.05)
                report['compositor_returncode_before_cleanup']=process.poll()
                if process.poll() is None:
                    final_frame=capture_frame(args.seconds,'frame')
                    report.update({key:value for key,value in final_frame.items() if key not in ('at','actual_at')})
                if args.stack and process.poll() is None:
                    native_pid=values['pid']
                    native_info=Path(f'/proc/{native_pid}/exe').stat()
                    if (native_info.st_dev,native_info.st_ino)!=(values['binary_device'],values['binary_inode']):raise RuntimeError('Owned child is not the launched native executable')
                    stack=subprocess.run(['gdb','-q','-batch','-ex','set pagination off','-ex','thread apply all bt 14','-p',str(native_pid)],capture_output=True,text=True,timeout=10)
                    (args.output/'native-stack.log').write_text(stack.stdout+stack.stderr)
                    report['stack_returncode']=stack.returncode
                    report['stack_captured']=stack.returncode==0 and bool(re.search(r'^#0\s',stack.stdout+stack.stderr,re.M))
                if sampler:
                    report['function_sampling']=sampler.stop()
                    (args.output/'function-samples.json').write_text(json.dumps(report['function_sampling'],indent=2)+'\n')
                report['elapsed']=time.monotonic()-start
                stop_owned(process);report['compositor_returncode_after_cleanup']=process.returncode;process=None
                deadline=time.monotonic()+2
                while Path(f"/proc/{values['pid']}").exists() and time.monotonic()<deadline:time.sleep(.05)
                report['native_child_present_after_cleanup']=Path(f"/proc/{values['pid']}").exists()
                log.flush()
            screen_log=(args.output/'run.log').read_text(errors='replace')
            report['sdl_wayland_reported']='[screen] wayland,' in screen_log
            report['sdl_x11_reported']='[screen] x11,' in screen_log
        report['audio_summary']=audio.summary
    except Exception as error:
        report['error']=str(error)
        raise
    finally:
        finish_compositor()
        (args.output/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
