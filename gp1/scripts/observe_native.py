#!/usr/bin/env python3
"""Read fixed diagnostic fields from an owned native process; never write state.

Linux /proc access must already allow observation (normally the probe is the
process's parent). No ptrace attach, permissions change, or state modification is
performed. Live snapshots are non-atomic; they are evidence, not game controls.
"""
from pathlib import Path
import argparse
import json
import os
import struct
import subprocess
import threading
import time
from collections import Counter

ROOT=Path(__file__).resolve().parents[1]

class NativeObserver:
    def __init__(self,pid,executable=ROOT/'build/gpolice-native'):
        self.pid=int(pid)
        self.executable=Path(executable).resolve()
        proc=Path('/proc')/str(self.pid)
        if (proc/'exe').resolve()!=self.executable:
            raise ValueError('Process is not the expected native executable')
        with self.executable.open('rb') as stream:header=stream.read(20)
        if header[:6]!=b'\x7fELF\x02\x01':
            raise ValueError('Observer supports the little-endian ELF64 native host only')
        kind=struct.unpack_from('<H',header,16)[0]
        if kind not in (2,3):raise ValueError('Unsupported executable type')
        symbols=subprocess.check_output(['nm','--defined-only',str(self.executable)],text=True)
        addresses={}
        for line in symbols.splitlines():
            fields=line.split()
            if len(fields)==3 and fields[2] in ('g_mem_base','g_cur_func','g_nrng'):
                if fields[2] in addresses:raise ValueError('Duplicate native observer symbol')
                addresses[fields[2]]=int(fields[0],16)
        if 'g_mem_base' not in addresses:raise ValueError('Expected one g_mem_base symbol')
        mappings=[]
        for line in (proc/'maps').read_text().splitlines():
            parts=line.split(None,5)
            if len(parts)==6 and int(parts[2],16)==0 and parts[5]==str(self.executable):
                mappings.append(int(parts[0].split('-')[0],16))
        if len(mappings)!=1:raise ValueError('Cannot identify native ELF load base')
        base=mappings[0] if kind==3 else 0
        self.symbol_addresses={name:address+base for name,address in addresses.items()}
        self.pointer_address=self.symbol_addresses['g_mem_base']
        self.fd=os.open(proc/'mem',os.O_RDONLY|os.O_CLOEXEC)
    def close(self):
        if self.fd is not None:os.close(self.fd);self.fd=None
    def __enter__(self):return self
    def __exit__(self,*unused):self.close()
    def read_function_sample(self):
        """Read only original entry and reservation count from the native host."""
        if self.fd is None:raise ValueError('Observer is closed')
        if 'g_cur_func' not in self.symbol_addresses or 'g_nrng' not in self.symbol_addresses:
            raise ValueError('Native function sampling symbols are unavailable')
        def word(name):
            data=os.pread(self.fd,4,self.symbol_addresses[name])
            if len(data)!=4:raise OSError('Short native function-sampling read')
            return struct.unpack('<I',data)[0]
        return word('g_cur_func'),word('g_nrng')
    def read_current_function(self):
        if self.fd is None:raise ValueError('Observer is closed')
        address=self.symbol_addresses.get('g_cur_func')
        if address is None:raise ValueError('Native function symbol is unavailable')
        data=os.pread(self.fd,4,address)
        if len(data)!=4:raise OSError('Short native function read')
        return struct.unpack('<I',data)[0]

    def read(self):
        if self.fd is None:raise ValueError('Observer is closed')
        def native(address,size):
            data=os.pread(self.fd,size,address)
            if len(data)!=size:raise OSError('Short process-memory read')
            return data
        memory=struct.unpack('<Q',native(self.pointer_address,8))[0]
        if not memory:raise ValueError('Native guest memory has not been initialized')
        def guest(address,fmt):
            size=struct.calcsize(fmt)
            if not 0<=address<=0x100000000-size:raise ValueError('Guest read exceeds the 32-bit address space')
            return struct.unpack(fmt,native(memory+address,size))
        def pointer(address,fmt):
            if not address:raise ValueError('Null guest pointer')
            return guest(address,fmt)
        x,y=guest(0x5052ec,'<ii')
        heading,pitch,bank=guest(0x5095b4,'<HHH')
        signed=lambda word:word if word<0x8000 else word-0x10000
        player=guest(0x531314,'<I')[0]
        selector=guest(0x509e88,'<I')[0]
        voices=[]
        for slot in range(32):
            ptr=guest(0x57a268+8*slot,'<I')[0]
            if ptr:
                try:
                    voices.append({'slot':slot,'pointer':hex(ptr),
                                   'source':hex(guest(ptr+12,'<I')[0]),
                                   'position':guest(ptr+20,'<I')[0],
                                   'length':guest(ptr+28,'<I')[0],
                                   'flags':guest(ptr+34,'<H')[0],
                                   'step':guest(ptr+38,'<H')[0]})
                except (OSError,ValueError):pass
        previews=[]
        for address in [0x505450,0x505454]:
            ptr=guest(address,'<I')[0]
            if ptr:
                try:previews.append({'owner':hex(address),'pointer':hex(ptr),'angle':guest(ptr+32,'<H')[0]})
                except (OSError,ValueError):pass
        result={'monotonic_seconds':time.monotonic(),'pid':self.pid,'non_atomic':True,
                'audio_voices':voices,'preview_models':previews,
                'audio':{'setting':guest(0x504fee,'<B')[0],
                         'mix_rate_hz':guest(0x8007ec,'<I')[0],
                         'mix_channels':guest(0x8007ea,'<H')[0],
                         'mix_bits':guest(0x8007f6,'<H')[0]},
                'cursor':{'x':x,'y':y,'hotspot_x':x+16,'hotspot_y':y+16},
                'menu_descriptor_506c18':hex(guest(0x506c18,'<I')[0]),
                'menu_kind_50535c':guest(0x50535c,'<I')[0],
                'menu_active_506c1c':hex(guest(0x506c1c,'<I')[0]),
                'menu_action_505618':guest(0x505618,'<I')[0],
                'menu_selection_505310':guest(0x505310,'<I')[0],
                'menu_page_5052a0':guest(0x5052a0,'<I')[0],
                'menu_page_5052a4':guest(0x5052a4,'<I')[0],
                'menu_gate_5324ac':guest(0x5324ac,'<I')[0],
                'pause_532494':guest(0x532494,'<I')[0],
                'actions_50b028':hex(guest(0x50b028,'<I')[0]),
                'controller_config_506d48':hex(guest(0x506d48,'<I')[0]),
                'controller_runtime_5324b8':hex(guest(0x5324b8,'<I')[0]),
                'keyboard_saved_52cd80':list(guest(0x52cd80,'<14I')),
                'keyboard_working_52cdb8':list(guest(0x52cdb8,'<14I')),
                'mission_selector_509e88':selector,
                'campaign_continuation_50506f':guest(0x50506f,'<B')[0],
                'progress_guard_531a0c':guest(0x531a0c,'<I')[0],
                'weapon_counters_531274':list(guest(0x531274,'<17i')),
                'render_dimensions_531938':list(guest(0x531938,'<II')),
                'camera_focal_541d28':guest(0x541d28,'<I')[0],
                'view_depth_setting_504fde':guest(0x504fde,'<B')[0],
                'simulation_time_509e90':guest(0x509e90,'<I')[0],
                'clock_pause_owners_525120':guest(0x525120,'<I')[0],
                'clock_time_52511c':guest(0x52511c,'<I')[0],
                'demo_recording_531a1c':guest(0x531a1c,'<I')[0],
                'demo_mode_509e60':guest(0x509e60,'<I')[0],
                'scan_countdown_53177c':guest(0x53177c,'<i')[0],
                'scan_target_51dc18':hex(guest(0x51dc18,'<I')[0]),
                'objectives_defined_531fcc':hex(guest(0x531fcc,'<I')[0]),
                'objectives_completed_5321b8':hex(guest(0x5321b8,'<I')[0]),
                'objectives_shown_5321b4':hex(guest(0x5321b4,'<I')[0]),
                'objectives_failed_5321ac':hex(guest(0x5321ac,'<I')[0]),
                'mission_accomplished_5321a0':guest(0x5321a0,'<I')[0],
                'mission_accomplished_time_5321a8':guest(0x5321a8,'<I')[0],
                'player_pointer_531314':hex(player),
                'orientation_5095b4_u16':{'heading':heading,'pitch':pitch,'bank':bank},
                'orientation_units':'65536 counts per full turn; heading wraps, pitch/bank may be read as signed words',
                'orientation_degrees':{'heading':heading*360/65536,'pitch':signed(pitch)*360/65536,'bank':signed(bank)*360/65536},
                'player_transform_pointer':None,'player_cached_position_i32':None}
        target=int(result['scan_target_51dc18'],16)
        if target:
            try:
                flags=guest(target+8,'<B')[0]
                result['scan_target_flags']=flags
                result['scan_target_in_reticle']=bool(flags&1)
                result['scan_target_scanned']=bool(flags&2)
                result['scan_target_pointer_stable']=guest(0x51dc18,'<I')[0]==target
            except (OSError,ValueError) as error:
                result['scan_target_read_error']=str(error)
        result['scan_candidates']=[]
        node=guest(0x51dc14,'<I')[0];seen=set()
        while node:
            if node in seen or len(seen)>=256:
                result['scan_list_error']='Cycle or more than 256 nodes';break
            seen.add(node)
            try:
                successor,kind,flags,obj=guest(node,'<IIII')
                candidate={'node':hex(node),'class':kind,'flags':flags&255,'object':hex(obj)}
                if obj:
                    candidate['object_type']=guest(obj+0x18,'<I')[0]
                    transform=guest(obj+0x2c,'<I')[0]
                    if transform:candidate['position']=list(guest(transform+0x68,'<iii'))
                    record=guest(obj+0x68,'<I')[0]
                    if record:
                        candidate['mission_record']=hex(record)
                        candidate['mission_object_id']=guest(record+4,'<i')[0]
                result['scan_candidates'].append(candidate);node=successor
            except (OSError,ValueError) as error:
                result['scan_list_error']=str(error);break
        if player:
            try:
                # Original 0x44f25a/0x44f261 follows this link; 0x479b4b
                # returns transform+0x68 after updating its cached world vector.
                # Observation only reads the cache and never calls that updater.
                transform=guest(player+0x2c,'<I')[0]
                health=guest(player+0x1f3,'<i')[0]
                result['player_health_raw']=health
                result['player_health_hud_percent']=max(0,health*100//5001)
                result['player_transform_pointer']=hex(transform)
                if transform:
                    result['player_cached_position_i32']=list(guest(transform+0x68,'<iii'))
                    result['player_velocity_i32']=list(guest(transform+0x80,'<iii'))
                result['player_pointer_stable']=guest(0x531314,'<I')[0]==player and guest(player+0x2c,'<I')[0]==transform
                result['position_units']='raw cached world-coordinate integers; no physical-distance conversion'
            except (OSError,ValueError) as error:
                result['player_read_error']=str(error)
        # Original 0x461b94 traverses MOB records; 0x461dbe reads its event
        # pointer array. Observe the loaded data, never invoke its callbacks.
        mission=guest(0x5321e8,'<I')[0]
        result.update(mission_root_5321e8=hex(mission),mission_objects=[],mission_events=[])
        if mission:
            try:
                count=guest(mission,'<H')[0]
                event_count=guest(mission+4,'<H')[0]
                result.update(mission_record_count=count,mission_event_count=event_count)
                if count>2048:raise ValueError('More than 2048 mission records')
                node=guest(mission+8,'<I')[0];seen=set()
                for index in range(count):
                    if node in seen:raise ValueError('Cycle in mission record list')
                    seen.add(node)
                    successor,identity,flags,category=pointer(node,'<IiBB')
                    if identity>=0:
                        entry={'record':hex(node),'id':identity,'flags':flags,
                               'category':category,'present':bool(flags&2)}
                        # Categories 0..4 are player/craft/vehicle/crate records.
                        # Other record types may own non-gameplay data at +0x18.
                        if flags&2 and category in (0,1,2,3,4):
                            obj=guest(node+0x18,'<I')[0]
                            entry['object']=hex(obj)
                            if obj:
                                transform=guest(obj+0x2c,'<I')[0]
                                if transform:
                                    entry['position']=list(guest(transform+0x68,'<iii'))
                                    entry['velocity']=list(guest(transform+0x80,'<iii'))
                        result['mission_objects'].append(entry)
                    node=successor
                if node:raise ValueError('Mission record list exceeds declared count')
            except (OSError,ValueError) as error:
                result['mission_records_error']=str(error)
            try:
                event_count=guest(mission+4,'<H')[0]
                if event_count>512:raise ValueError('More than 512 mission events')
                table=guest(mission+0x10,'<I')[0]
                seen=set()
                for index in range(event_count):
                    event=pointer(table+index*4 if table else 0,'<I')[0]
                    if event in seen:raise ValueError('Duplicate mission event pointer')
                    seen.add(event)
                    identity,active,condition=pointer(event,'<BBB')
                    result['mission_events'].append({'index':index,'event':hex(event),
                        'id':identity,'active':active,'condition':condition})
            except (OSError,ValueError) as error:
                result['mission_events_error']=str(error)
            result['mission_root_stable']=guest(0x5321e8,'<I')[0]==mission
            result['mission_selector_stable']=guest(0x509e88,'<I')[0]==selector
        # Gate list decoding is grounded in original 0x460f90/0x461a84.
        gate_head=guest(0x50a770,'<I')[0];node=gate_head;seen=set()
        result['gates']=[]
        try:
            while node:
                if node in seen or len(seen)>=128:raise ValueError('Cycle or more than 128 gates')
                seen.add(node)
                successor=guest(node,'<I')[0]
                result['gates'].append({'node':hex(node),
                    'source':guest(node+0x1c,'<H')[0],
                    'destination':guest(node+0x3a,'<I')[0],
                    'open':guest(node+0x4c,'<I')[0]})
                node=successor
        except (OSError,ValueError) as error:
            result['gates_error']=str(error)
        result['gate_head_stable']=guest(0x50a770,'<I')[0]==gate_head
        # IsInDome 0x461520 classifies X/Z against GRD rectangles. This is a
        # positional observation, not proof of tunnel crossing. The resource
        # handle may be tagged; resolving it would mutate state, so skip it.
        result.update(player_dome_by_bounds=None,player_region_candidates=[])
        grid=guest(0x514d38,'<I')[0]
        position=result['player_cached_position_i32']
        if grid and position:
            if grid&3:
                result['region_observation_unavailable']='Tagged GRD resource; read-only observer will not resolve it'
            else:
                try:
                    count=guest(grid+2,'<H')[0]
                    if not 0<count<=128:raise ValueError('GRD region count outside 1..128')
                    table=guest(grid+4,'<I')[0]
                    for index in range(count):
                        region=pointer(table+index*4 if table else 0,'<I')[0]
                        x,z=pointer(region,'<ii')
                        width,depth=guest(region+12,'<bb')
                        if width<=0 or depth<=0:raise ValueError('Nonpositive GRD region dimensions')
                        if x<=position[0]<=x+(width<<17) and z<=position[2]<=z+(depth<<17):
                            result['player_region_candidates'].append(index)
                    if len(result['player_region_candidates'])==1:
                        result['player_dome_by_bounds']=result['player_region_candidates'][0]
                    result['region_root_stable']=guest(0x514d38,'<I')[0]==grid
                    result['region_observation']='Original IsInDome X/Z bounds; not tunnel traversal proof'
                except (OSError,ValueError) as error:
                    result['region_read_error']=str(error)
        return result

class FunctionSampler:
    """Bounded, read-only 1 ms polling of the original entry published by HLE."""
    def __init__(self,observer,start_at,stop_at):
        if stop_at<=start_at:raise ValueError('Empty native function sample window')
        self.observer=observer;self.start_at=start_at;self.stop_at=stop_at
        self.stop_event=threading.Event();self.thread=None
        self.counts=Counter();self.reservation_count=None;self.error=None
        self.first_at=None;self.last_at=None
    def start(self):
        if self.thread is not None:raise ValueError('Native function sampler already started')
        self.thread=threading.Thread(target=self._run,name='native-function-sampler',daemon=True)
        self.thread.start()
        return self
    def _run(self):
        try:
            if self.stop_event.wait(max(0,self.start_at-time.monotonic())):return
            _,self.reservation_count=self.observer.read_function_sample()
            next_at=time.monotonic()
            while not self.stop_event.is_set() and next_at<self.stop_at:
                now=time.monotonic()
                if now>=self.stop_at:break
                entry=self.observer.read_current_function()
                if self.first_at is None:self.first_at=now
                self.last_at=now;self.counts[entry]+=1
                next_at+=.001
                if next_at<now:next_at=now+.001
                self.stop_event.wait(max(0,next_at-time.monotonic()))
        except (OSError,ValueError) as error:self.error=str(error)
    def stop(self):
        self.stop_event.set()
        if self.thread is not None:self.thread.join(timeout=2)
        if self.thread is not None and self.thread.is_alive():raise RuntimeError('Native function sampler did not stop')
        return self.result()
    def result(self):
        counts=sorted(self.counts.items(),key=lambda pair:(-pair[1],pair[0]))
        return {'kind':'read-only non-atomic original-entry polling, not a native stack profile',
                'requested_period_ms':1,'window_start_monotonic':self.start_at,
                'window_end_monotonic':self.stop_at,'first_sample_monotonic':self.first_at,
                'last_sample_monotonic':self.last_at,'reservation_count_once':self.reservation_count,
                'samples':sum(self.counts.values()),'distinct_entries':len(counts),
                'entries':[{'original_entry':f'0x{entry:08x}','samples':count} for entry,count in counts],
                'error':self.error}

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('pid',type=int)
    parser.add_argument('--executable',type=Path,default=ROOT/'build/gpolice-native')
    args=parser.parse_args()
    with NativeObserver(args.pid,args.executable) as observer:
        print(json.dumps(observer.read(),indent=2))
if __name__=='__main__':main()
