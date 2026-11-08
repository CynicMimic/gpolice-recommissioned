#!/usr/bin/env python3
"""Navigate an owned private X11 probe using observations and ordinary input.

Only reads JSON observations and appends keyboard/mouse actions to a live-action
queue. Never opens process memory, invokes guest functions, starts a game, or
changes mission state. This is a bounded flight aid, not an obstacle planner.
"""
from pathlib import Path
import argparse
import fcntl
import json
import math
import os
import tempfile
import time

ROOT=Path(__file__).resolve().parents[1]


def angle_error(target,current):
    return (target-current+180.0)%360.0-180.0


def projected_velocity(velocity,heading):
    radians=math.radians(heading)
    forward=velocity[0]*math.sin(radians)+velocity[2]*math.cos(radians)
    lateral=velocity[0]*math.cos(radians)-velocity[2]*math.sin(radians)
    return forward,lateral


class ObservationGuard:
    """Tolerate blocked screenshot sampling without acting on old state."""
    def __init__(self,grace=8.0):
        self.grace=grace;self.since=None
    def update(self,timestamp,now):
        age=now-timestamp
        if age<0:raise ValueError('Observation timestamp is in the future')
        if age<=1:
            interruption=0 if self.since is None else now-self.since
            self.since=None
            return 'fresh',interruption
        if self.since is None:self.since=now
        return ('stop' if now-self.since>=self.grace else 'wait'),now-self.since


def decide(state,target,*,mode='thrust',cruise=2000.0,scale=4.0,
           horizontal_tolerance=2500.0,vertical_tolerance=1200.0,
           vertical_radius=40000.0,final_heading=None):
    """Pure feedback decision. Native velocity is world-space, not craft-local."""
    position=state['player_cached_position_i32'];velocity=state['player_velocity_i32']
    heading=state['orientation_degrees']['heading'];pitch=state['orientation_degrees']['pitch']
    dx,dy,dz=(target[i]-position[i] for i in range(3))
    distance=math.hypot(dx,dz);speed=math.hypot(velocity[0],velocity[2])
    forward,lateral=projected_velocity(velocity,heading)
    result={'phase':'settle','actions':[],'distance':distance,'altitude_error':dy,
            'forward_velocity':forward,'lateral_velocity':lateral}
    def action(phase,**values):
        result.update(phase=phase,actions=[values]);return result
    def neutralize():
        if abs(forward)>250:
            # Opposite short thrust pulses, with a fresh observation between
            # each. No assumption that release or airbrake clears throttle.
            return action('neutralize_thrust',key='s' if forward>0 else 'w',hold=.06)
        return result
    if abs(pitch)>.3:
        return action('level_pitch',move=[0,round(-pitch/.15)])
    horizontal_done=distance<=horizontal_tolerance
    vertical_done=abs(dy)<=vertical_tolerance
    if horizontal_done and vertical_done:
        if abs(forward)>250:return neutralize()
        if speed>350 or abs(velocity[1])>400:return result
        if final_heading is not None and abs(angle_error(final_heading,heading))>.5:
            return action('final_heading',move=[round(angle_error(final_heading,heading)/.15),0])
        result['phase']='arrived';return result
    # Complete the long horizontal leg before descending near the target. The
    # caller must inspect terrain; this avoids an immediate blind descent from
    # the raised starting pad. Set vertical_radius large for vertical-first.
    if not vertical_done and distance<=vertical_radius:
        if abs(forward)>250:return neutralize()
        if speed>350:return result
        # Release hover input early when momentum already covers the remainder.
        if dy*velocity[1]>0 and abs(dy)<abs(velocity[1])*scale*.35:
            return result
        hold=max(.05,min(.16,abs(dy)/(4500*scale)*.45))
        return action('altitude',key='space' if dy>0 else 'Control_L',hold=round(hold,4))
    if horizontal_done:
        return neutralize()
    bearing=math.degrees(math.atan2(dx,dz))%360
    desired=(bearing-90)%360 if mode=='strafe' else bearing
    error=angle_error(desired,heading)
    if abs(error)>2:
        if abs(forward)>250:return neutralize()
        if speed>350:return result
        return action('aim',move=[round(error/.15),0])
    if mode=='strafe':
        if abs(forward)>250:return neutralize()
        desired_lateral=min(2500,(distance-horizontal_tolerance)/(scale*1.0))
        if lateral>desired_lateral+250:return result
        hold=max(.05,min(.35,(distance-horizontal_tolerance)/(2500*scale)*.6))
        return action('strafe',key='e',hold=round(hold,4))
    desired_forward=min(cruise,(distance-horizontal_tolerance)/(scale*1.5))
    difference=desired_forward-forward
    if abs(difference)>200:
        # Empirical response varies with simulated time/frame rate. Short
        # pulses and observed velocity keep the loop independent of wall speed.
        hold=max(.05,min(.10,abs(difference)/12000))
        return action('thrust',key='w' if difference>0 else 's',hold=round(hold,4))
    result['phase']='coast';return result


def latest_observation(path):
    # Tail only: long probes can accumulate large full-state observations.
    with path.open('rb') as stream:
        stream.seek(0,os.SEEK_END);size=stream.tell()
        stream.seek(max(0,size-1024*1024))
        lines=stream.read().splitlines()
    for line in reversed(lines):
        try:value=json.loads(line)
        except (json.JSONDecodeError,UnicodeDecodeError):continue
        if isinstance(value,dict) and isinstance(value.get('state'),dict):return value
    raise ValueError('No complete observation with state')


def append_batch(path,expected,actions,elapsed,probe_seconds,delay=.18):
    """Append atomically; reject another writer and bound every input/release."""
    if path.is_symlink():raise ValueError('Queue must not be a symlink')
    current=json.loads(path.read_text())
    if current!=expected:raise ValueError('Queue changed outside this navigator; stop to avoid conflicting input')
    if not isinstance(current,list):raise ValueError('Queue must contain an action list')
    batch=[]
    for action in actions:
        event=dict(action,at=round(elapsed+delay,4))
        end=event['at']+(0 if 'move' in event else event.get('hold',.08))
        if not elapsed+.1<=event['at']<=end<=elapsed+.8:raise ValueError('Input exceeds bounded future horizon')
        if end>=probe_seconds-.5:raise ValueError('Input would outlive private probe')
        if 'move' in event:
            if 'hold' in event or len(event['move'])!=2 or any(not isinstance(v,int) or abs(v)>2400 for v in event['move']):
                raise ValueError('Invalid bounded mouse motion')
        elif event.get('key') not in ('w','s','q','e','space','Control_L','Shift_L','Escape') or not .04<=event.get('hold',.08)<=.4:
            raise ValueError('Invalid bounded flight key')
        batch.append(event)
    updated=current+batch
    name=None
    try:
        with tempfile.NamedTemporaryFile('w',dir=path.parent,prefix=path.name+'.',suffix='.tmp',delete=False) as stream:
            name=stream.name;json.dump(updated,stream,indent=2);stream.write('\n');stream.flush();os.fsync(stream.fileno())
        if path.is_symlink() or json.loads(path.read_text())!=current:raise ValueError('Queue changed while preparing append')
        os.replace(name,path);name=None
    finally:
        if name:os.unlink(name)
    return updated,batch


def local_regular(path):
    if path.is_symlink() or not path.is_file():raise ValueError('Expected existing regular local file: '+str(path))
    resolved=path.resolve()
    if not resolved.is_relative_to((ROOT/'local').resolve()):raise ValueError('Probe files must be inside native-recomp/local')
    return resolved


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('observations',type=Path);parser.add_argument('queue',type=Path)
    parser.add_argument('--target',type=float,nargs=3,required=True,metavar=('X','Y','Z'))
    parser.add_argument('--probe-seconds',type=float,required=True,help='Total duration passed to the owning probe')
    parser.add_argument('--seconds',type=float,default=90,help='Bounded navigator duration, at most 600 seconds')
    parser.add_argument('--mode',choices=('thrust','strafe'),default='thrust')
    parser.add_argument('--cruise',type=float,default=2000,help='Forward native velocity target; range 300..3000')
    parser.add_argument('--horizontal-tolerance',type=float,default=2500)
    parser.add_argument('--vertical-tolerance',type=float,default=1200)
    parser.add_argument('--vertical-radius',type=float,default=40000)
    parser.add_argument('--heading',type=float,help='Final facing direction once position is reached')
    parser.add_argument('--minimum-health',type=float,default=80)
    parser.add_argument('--stall-seconds',type=float,default=10)
    parser.add_argument('--stale-seconds',type=float,default=8,help='Wait without input for blocked observation sampling, at most 30 seconds')
    parser.add_argument('--log',type=Path,required=True,help='New JSONL audit log under local; refuses overwrite')
    parser.add_argument('--dry-run',action='store_true',help='Describe one decision without editing the queue')
    parser.add_argument('--no-pause-on-arrival',action='store_true')
    args=parser.parse_args()
    numbers=[*args.target,args.probe_seconds,args.seconds,args.cruise,args.horizontal_tolerance,args.vertical_tolerance,args.vertical_radius,args.minimum_health,args.stall_seconds,args.stale_seconds]
    if not all(math.isfinite(v) for v in numbers) or (args.heading is not None and not math.isfinite(args.heading)):parser.error('Arguments must be finite')
    if not 1<=args.seconds<=600 or not 300<=args.cruise<=3000 or not 0<args.minimum_health<=100 or not 2<=args.stall_seconds<=60:parser.error('Duration, cruise, health or stall bound invalid')
    if not 1<=args.stale_seconds<=30:parser.error('Stale observation grace must be 1..30 seconds')
    if min(args.horizontal_tolerance,args.vertical_tolerance,args.vertical_radius)<=0:parser.error('Tolerances/radius must be positive')
    observations=local_regular(args.observations);queue=local_regular(args.queue)
    if args.log.is_symlink() or not args.log.resolve().is_relative_to((ROOT/'local').resolve()):parser.error('Audit log must be under local and not a symlink')
    log=args.log.open('x',buffering=1)
    lock=os.open(str(queue)+'.navigator.lock',os.O_CREAT|os.O_RDWR|os.O_NOFOLLOW,0o600)
    try:fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
    except BlockingIOError:os.close(lock);log.close();parser.error('Another navigator owns this queue')
    expected=json.loads(queue.read_text());start=time.monotonic();last=None;owned_pid=None
    next_ready=0.0;best=float('inf');progress=start;scale=4.0;arrivals=0;reason='timeout'
    freshness=ObservationGuard(args.stale_seconds)
    def audit(value):log.write(json.dumps(dict(wall_seconds=time.monotonic()-start,**value))+'\n')
    def pause(observation,elapsed):
        nonlocal expected
        state=observation['state']
        # Never toggle a paused/menu state or send input based on a stale read.
        if state.get('pause_532494') or time.monotonic()-state['monotonic_seconds']>1:return
        if state.get('menu_gate_5324ac',0)!=1:return
        if elapsed+.7>=args.probe_seconds:return
        expected,batch=append_batch(queue,expected,[{'key':'Escape','hold':.08}],elapsed,args.probe_seconds)
        audit({'kind':'pause','actions':batch,'reason':reason})
    audit({'kind':'start','target':args.target,'mode':args.mode,'probe_seconds':args.probe_seconds,'limits':{'seconds':args.seconds,'minimum_health':args.minimum_health,'stall_seconds':args.stall_seconds},'dry_run':args.dry_run})
    print(json.dumps({'navigator':'started','target':args.target,'mode':args.mode,'log':str(args.log)}),flush=True)
    try:
        while time.monotonic()-start<args.seconds:
            now=time.monotonic()
            observation=latest_observation(observations);state=observation['state']
            age=now-state['monotonic_seconds'];elapsed=observation['at']+age
            if elapsed>=args.probe_seconds-1:reason='probe_deadline';break
            freshness_state,interruption=freshness.update(state['monotonic_seconds'],now)
            if freshness_state=='stop':reason='stale_observation';break
            if freshness_state=='wait':
                if interruption==0:audit({'kind':'observation_wait','age':age,'grace_seconds':args.stale_seconds})
                time.sleep(.1);continue
            if interruption:
                # A capture can block the probe's sampling loop. Exclude this
                # blind interval from the stall timer and velocity estimate.
                progress+=interruption;last=None
                audit({'kind':'observation_recovered','wait_seconds':interruption})
            if owned_pid is None:owned_pid=state['pid']
            if state['pid']!=owned_pid:reason='probe_pid_changed';break
            if json.loads(queue.read_text())!=expected:reason='queue_changed';break
            if any(float(a['at'])+(0 if 'move' in a else float(a.get('hold',.08)))>elapsed+.8 for a in expected):
                reason='preexisting_future_input';break
            if state.get('pause_532494'):reason='already_paused';break
            if state.get('player_health_hud_percent',100)<args.minimum_health:reason='low_health';break
            gate=state.get('menu_gate_5324ac',0)
            if not gate&1 or gate&0x3fe0 or not state.get('player_pointer_stable') or not state.get('player_cached_position_i32'):
                reason='not_stable_flight';break
            if last and observation['at']>last['at']:
                dt=observation['at']-last['at'];p=state['player_cached_position_i32'];old=last['state']['player_cached_position_i32']
                measured=math.hypot(p[0]-old[0],p[2]-old[2])/dt
                velocity=state['player_velocity_i32'];native=math.hypot(velocity[0],velocity[2])
                if native>350 and measured>500:
                    ratio=measured/native
                    if .5<=ratio<=20:scale=.8*scale+.2*ratio
            last=observation
            if observation['at']<next_ready:time.sleep(.06);continue
            decision=decide(state,args.target,mode=args.mode,cruise=args.cruise,scale=scale,
                horizontal_tolerance=args.horizontal_tolerance,vertical_tolerance=args.vertical_tolerance,
                vertical_radius=args.vertical_radius,final_heading=args.heading)
            # Progress in either horizontal travel or final height correction.
            error=decision['distance']+abs(decision['altitude_error'])
            if error<best-250:best=error;progress=now
            elif now-progress>args.stall_seconds:reason='stalled';break
            audit({'kind':'decision','at':observation['at'],'position':state['player_cached_position_i32'],
                'velocity':state['player_velocity_i32'],'heading':state['orientation_degrees']['heading'],
                'health':state['player_health_hud_percent'],'world_rate_per_native_velocity':scale,**decision})
            if args.dry_run:print(json.dumps(decision),flush=True);reason='dry_run';break
            if decision['phase']=='arrived':
                arrivals+=1
                if arrivals>=3:reason='arrived';break
            else:arrivals=0
            if decision['actions']:
                expected,batch=append_batch(queue,expected,decision['actions'],elapsed,args.probe_seconds)
                next_ready=max(e['at']+e.get('hold',0) for e in batch)+.18
                audit({'kind':'queued','actions':batch})
            else:next_ready=elapsed+.15
            time.sleep(.06)
        if last and not args.dry_run and reason not in ('queue_changed','probe_pid_changed','preexisting_future_input','already_paused') and not(reason=='arrived' and args.no_pause_on_arrival):
            # Wait only for our short pending key release before pausing.
            wait=max(0,next_ready-(last['at']+time.monotonic()-last['state']['monotonic_seconds']))
            if wait:time.sleep(min(wait,.8))
            observation=latest_observation(observations)
            elapsed=observation['at']+time.monotonic()-observation['state']['monotonic_seconds']
            pause(observation,elapsed)
        summary={'kind':'finished','reason':reason,'target':args.target,'last_observed_at':last['at'] if last else None,'queue_actions':len(expected)}
        audit(summary);print(json.dumps(summary),flush=True)
        return 0 if reason in ('arrived','dry_run') else 2
    except (OSError,ValueError,KeyError) as error:
        audit({'kind':'error','message':str(error)})
        print(json.dumps({'navigator':'stopped','error':str(error)}),flush=True);return 2
    finally:log.close();os.close(lock)


if __name__=='__main__':raise SystemExit(main())
