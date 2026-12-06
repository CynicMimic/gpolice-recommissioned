#!/usr/bin/env python3
"""Validate read-only diagnostic decoding with owned sparse files, not a game."""
from pathlib import Path
import importlib.util
import os
import struct
import tempfile
import time
import unittest
from unittest.mock import patch

root=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('native_observer',root/'scripts/observe_native.py')
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)


class ObserverTests(unittest.TestCase):
    def setUp(self):
        self.fixture=tempfile.TemporaryFile()
        self.fixture.truncate(0x710000)
        self.base=0x1000
        os.pwrite(self.fixture.fileno(),struct.pack('<Q',self.base),0x100)
        self.put(0x5052ec,'<ii',220,190)
        self.put(0x5095b4,'<HHH',0x4000,0xc000,0x2000)
        self.put(0x5324ac,'<I',7)
        self.put(0x532494,'<I',1)
        self.put(0x53177c,'<i',-1)
        self.put(0x51dc18,'<I',0x620000)
        self.put(0x51dc14,'<I',0x620000)
        self.put(0x620000,'<IIII',0,4,3,0x600000)
        self.put(0x531fcc,'<I',0x10003)
        self.put(0x5321b8,'<I',1)
        self.put(0x5321b4,'<I',3)
        self.put(0x531314,'<I',0x600000)
        self.put(0x60002c,'<I',0x610000)
        self.put(0x600068,'<I',0x631000)
        self.put(0x6001f3,'<i',5001)
        self.put(0x610068,'<iii',1100000,20000,1800000)
        self.put(0x610080,'<iii',-2500,75,3000)
        self.put(0x50b028,'<I',0x100)
        self.put(0x509e90,'<I',123456)
        self.put(0x5321a0,'<I',1)
        self.put(0x5321a8,'<I',123400)
        # One authored fighter record and two event records.
        self.put(0x5321e8,'<I',0x630000)
        self.put(0x630000,'<H',1)
        self.put(0x630004,'<H',2)
        self.put(0x630008,'<I',0x631000)
        self.put(0x630010,'<I',0x632000)
        self.put(0x631000,'<IiBB',0,8,2,1)
        self.put(0x631018,'<I',0x600000)
        self.put(0x632000,'<II',0x633000,0x633100)
        self.put(0x633000,'<BBB',3,0,21)
        self.put(0x633100,'<BBB',4,1,19)
        self.put(0x50a770,'<I',0x640000)
        self.put(0x64001c,'<H',3)
        self.put(0x64003a,'<I',4)
        self.put(0x64004c,'<I',1)
        # GRD table order includes domains 0..3; region 3 matches the player.
        self.put(0x514d38,'<I',0x650000)
        self.put(0x650002,'<H',4)
        self.put(0x650004,'<I',0x651000)
        for i in range(4):
            self.put(0x651000+i*4,'<I',0x652000+i*0x100)
            self.put(0x652000+i*0x100,'<ii',-1000000,0)
            self.put(0x65200c+i*0x100,'<bb',1,1)
        self.put(0x652300,'<ii',917504,1572864)
        self.put(0x65230c,'<bb',6,5)
        self.observer=module.NativeObserver.__new__(module.NativeObserver)
        self.observer.fd=os.open('/proc/self/fd/'+str(self.fixture.fileno()),os.O_RDONLY)
        self.observer.pointer_address=0x100;self.observer.pid=os.getpid()
        self.observer.symbol_addresses={'g_cur_func':0x300,'g_nrng':0x304}

    def put(self,address,fmt,*values):
        os.pwrite(self.fixture.fileno(),struct.pack(fmt,*values),self.base+address)

    def tearDown(self):
        self.observer.close();self.fixture.close()

    def test_existing_fields_and_read_only_file(self):
        state=self.observer.read()
        self.assertEqual(state['cursor'],{'x':220,'y':190,'hotspot_x':236,'hotspot_y':206})
        self.assertEqual(state['orientation_degrees'],{'heading':90.,'pitch':-90.,'bank':45.})
        self.assertEqual(state['player_cached_position_i32'],[1100000,20000,1800000])
        self.assertEqual(state['player_velocity_i32'],[-2500,75,3000])
        self.assertEqual(state['actions_50b028'],'0x100')
        self.assertEqual(state['player_health_hud_percent'],100)
        self.assertEqual(state['objectives_completed_5321b8'],'0x1')
        self.assertTrue(state['non_atomic'] and state['player_pointer_stable'])
        self.assertTrue(state['scan_target_in_reticle'] and state['scan_target_scanned'])
        self.assertTrue(state['scan_target_pointer_stable'])
        self.assertEqual(state['scan_candidates'][0]['mission_object_id'],8)
        with self.assertRaises(OSError):os.pwrite(self.observer.fd,b'x',0)

    def test_bounded_read_only_function_sampling(self):
        os.pwrite(self.fixture.fileno(),struct.pack('<II',0x498430,17),0x300)
        self.assertEqual(self.observer.read_function_sample(),(0x498430,17))
        start=time.monotonic()+.005
        sampler=module.FunctionSampler(self.observer,start,start+.035).start()
        time.sleep(.055)
        result=sampler.stop()
        self.assertIsNone(result['error'])
        self.assertEqual(result['reservation_count_once'],17)
        self.assertGreater(result['samples'],0)
        self.assertEqual(result['entries'],[{'original_entry':'0x00498430','samples':result['samples']}])
        self.assertLessEqual(result['last_sample_monotonic'],result['window_end_monotonic'])
        with self.assertRaises(OSError):os.pwrite(self.observer.fd,b'x',0x300)

    def test_mission_records_events_gates_and_dome(self):
        state=self.observer.read()
        self.assertEqual(state['simulation_time_509e90'],123456)
        self.assertEqual(state['mission_accomplished_5321a0'],1)
        self.assertEqual(state['mission_accomplished_time_5321a8'],123400)
        self.assertEqual(state['mission_objects'][0]['id'],8)
        self.assertTrue(state['mission_objects'][0]['present'])
        self.assertEqual(state['mission_objects'][0]['position'],[1100000,20000,1800000])
        self.assertEqual([(e['id'],e['active'],e['condition']) for e in state['mission_events']],[(3,0,21),(4,1,19)])
        self.assertTrue(state['mission_root_stable'] and state['gate_head_stable'])
        self.assertEqual(state['gates'][0],{'node':'0x640000','source':3,'destination':4,'open':1})
        self.assertEqual(state['player_dome_by_bounds'],3)
        self.assertEqual(state['player_region_candidates'],[3])
        self.assertTrue(state['region_root_stable'])

    def test_null_roots_and_optional_objects(self):
        for field in (0x531314,0x51dc18,0x51dc14,0x5321e8,0x50a770,0x514d38):self.put(field,'<I',0)
        state=self.observer.read()
        self.assertIsNone(state['player_cached_position_i32'])
        self.assertNotIn('scan_target_flags',state)
        for key in ('scan_candidates','mission_objects','mission_events','gates','player_region_candidates'):self.assertEqual(state[key],[])
        self.assertIsNone(state['player_dome_by_bounds'])
        self.assertFalse(any(key.endswith('_error') for key in state))

    def test_invalid_pointers(self):
        for field in (0x531314,0x51dc18,0x51dc14,0x5321e8,0x50a770):self.put(field,'<I',0xfffffff0)
        state=self.observer.read()
        for key in ('player_read_error','scan_target_read_error','scan_list_error','mission_records_error','mission_events_error','gates_error'):self.assertIn(key,state)
        self.put(0x5321e8,'<I',0x630000)
        self.put(0x630010,'<I',0)
        self.put(0x630008,'<I',0)
        state=self.observer.read()
        self.assertIn('Null',state['mission_records_error'])
        self.assertIn('Null',state['mission_events_error'])

    def test_cycles_duplicate_events_and_caps(self):
        self.put(0x620000,'<I',0x620000)
        self.put(0x630000,'<H',2)
        self.put(0x631000,'<I',0x631000)
        self.put(0x632004,'<I',0x633000)
        self.put(0x640000,'<I',0x640000)
        state=self.observer.read()
        self.assertIn('Cycle',state['scan_list_error'])
        self.assertIn('Cycle',state['mission_records_error'])
        self.assertIn('Duplicate',state['mission_events_error'])
        self.assertIn('Cycle',state['gates_error'])
        self.put(0x630000,'<H',2049)
        self.put(0x630004,'<H',513)
        state=self.observer.read()
        self.assertIn('2048',state['mission_records_error'])
        self.assertIn('512',state['mission_events_error'])
        self.assertEqual(state['mission_objects'],[])
        self.assertEqual(state['mission_events'],[])
        self.put(0x630000,'<H',0)
        self.assertIn('exceeds declared count',self.observer.read()['mission_records_error'])

    def test_region_tags_bounds_and_errors(self):
        self.put(0x514d38,'<I',0x650001)
        state=self.observer.read()
        self.assertIsNone(state['player_dome_by_bounds'])
        self.assertIn('Tagged',state['region_observation_unavailable'])
        self.put(0x514d38,'<I',0x650000)
        self.put(0x650002,'<H',129)
        self.assertIn('count',self.observer.read()['region_read_error'])
        self.put(0x650002,'<H',4)
        self.put(0x650004,'<I',0)
        self.assertIn('Null',self.observer.read()['region_read_error'])
        self.put(0x650004,'<I',0x651000)
        self.put(0x65230c,'<bb',0,5)
        self.assertIn('dimensions',self.observer.read()['region_read_error'])
        self.put(0x65230c,'<bb',6,5)
        self.put(0x610068,'<iii',2000000,20000,1800000)
        self.assertEqual(self.observer.read()['player_region_candidates'],[])
        self.put(0x610068,'<iii',1100000,20000,1800000)
        self.put(0x652200,'<ii',917504,1572864)
        self.put(0x65220c,'<bb',6,5)
        state=self.observer.read()
        self.assertEqual(state['player_region_candidates'],[2,3])
        self.assertIsNone(state['player_dome_by_bounds'])

    def test_changed_root_is_not_reported_stable(self):
        original=os.pread;reads={}
        addresses={self.base+address for address in (0x5321e8,0x50a770,0x514d38)}
        def changing(fd,size,address):
            if address in addresses:
                reads[address]=reads.get(address,0)+1
                if reads[address]>1:return bytes(size)
            return original(fd,size,address)
        with patch.object(module.os,'pread',side_effect=changing):state=self.observer.read()
        for key in ('mission_root_stable','gate_head_stable','region_root_stable'):self.assertFalse(state[key])

    def test_absent_and_nongameplay_records_do_not_dereference(self):
        self.put(0x631018,'<I',0xfffffff0)
        self.put(0x631008,'<BB',0,1)
        state=self.observer.read()
        self.assertFalse(state['mission_objects'][0]['present'])
        self.assertNotIn('object',state['mission_objects'][0])
        self.put(0x631008,'<BB',2,9)
        state=self.observer.read()
        self.assertNotIn('object',state['mission_objects'][0])
        self.assertNotIn('mission_records_error',state)


if __name__=='__main__':unittest.main()
