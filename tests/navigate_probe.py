#!/usr/bin/env python3
"""Pure controller and queue safety tests; no display/game/process-memory use."""
from pathlib import Path
import importlib.util
import json
import tempfile
import unittest

root=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('navigator',root/'scripts/navigate_probe.py')
nav=importlib.util.module_from_spec(spec);spec.loader.exec_module(nav)


def state(position=(0,10000,0),velocity=(0,0,0),heading=0,pitch=0):
    return {'player_cached_position_i32':list(position),'player_velocity_i32':list(velocity),
            'orientation_degrees':{'heading':heading,'pitch':pitch}}


class NavigationTests(unittest.TestCase):
    def test_stale_observations_wait_without_decisions_then_recover_or_stop(self):
        guard=nav.ObservationGuard(grace=8)
        self.assertEqual(guard.update(10,10.2),('fresh',0))
        self.assertEqual(guard.update(10,11.2),('wait',0))
        self.assertEqual(guard.update(10,18.2),('wait',7))
        status,interruption=guard.update(18.3,18.4)
        self.assertEqual(status,'fresh');self.assertAlmostEqual(interruption,7.2)
        self.assertIsNone(guard.since)
        self.assertEqual(guard.update(18.3,20),('wait',0))
        self.assertEqual(guard.update(18.3,28),('stop',8))
        with self.assertRaises(ValueError):guard.update(31,30)

    def test_heading_wrap_and_world_velocity_projection(self):
        self.assertEqual(nav.angle_error(1,359),2)
        self.assertEqual(nav.angle_error(359,1),-2)
        self.assertAlmostEqual(nav.projected_velocity((2000,0,0),90)[0],2000)
        self.assertAlmostEqual(nav.projected_velocity((2000,0,0),90)[1],0)
        self.assertAlmostEqual(nav.projected_velocity((2000,0,0),0)[1],2000)

    def test_first_gate_bearing_and_final_heading(self):
        initial=state((214016,27307,2014891))
        decision=nav.decide(initial,(590000,10240,1818624))
        self.assertEqual(decision['phase'],'aim')
        self.assertAlmostEqual(decision['actions'][0]['move'][0]*.15,117.6,delta=.15)
        crossed=nav.decide(state((1081344,10240,1818624),heading=0),
                           (1081344,10240,1818624),final_heading=90)
        self.assertEqual(crossed['actions'],[{'move':[600,0]}])
        self.assertEqual(nav.decide(state((1081344,10240,1818624),heading=90),
                         (1081344,10240,1818624),final_heading=90)['phase'],'arrived')

    def test_turn_requires_throttle_neutralization_and_release(self):
        decision=nav.decide(state(velocity=(0,0,2000)),(100000,10000,0))
        self.assertEqual(decision['phase'],'neutralize_thrust')
        self.assertEqual(decision['actions'][0]['key'],'s')
        decision=nav.decide(state(velocity=(0,0,-1000)),(100000,10000,0))
        self.assertEqual(decision['actions'][0]['key'],'w')
        decision=nav.decide(state(velocity=(1000,0,0)),(100000,10000,0))
        self.assertEqual(decision['actions'],[])

    def test_thrust_braking_uses_distance_and_observed_velocity(self):
        decision=nav.decide(state(),(0,10000,100000))
        self.assertEqual(decision['actions'][0]['key'],'w')
        decision=nav.decide(state(velocity=(0,0,2000)),(0,10000,5000))
        self.assertEqual(decision['actions'][0]['key'],'s')
        decision=nav.decide(state(velocity=(0,0,2000)),(0,10000,100000))
        self.assertEqual(decision['phase'],'coast')
        decision=nav.decide(state(velocity=(0,0,2000)),(0,10000,0))
        self.assertEqual(decision['phase'],'neutralize_thrust')

    def test_strafe_and_altitude_gates(self):
        decision=nav.decide(state(),(100000,10000,0),mode='strafe')
        self.assertEqual(decision['actions'][0]['key'],'e')
        self.assertLessEqual(decision['actions'][0]['hold'],.35)
        decision=nav.decide(state(),(0,20000,0))
        self.assertEqual(decision['actions'][0]['key'],'space')
        decision=nav.decide(state(),(0,2000,0))
        self.assertEqual(decision['actions'][0]['key'],'Control_L')
        decision=nav.decide(state(velocity=(0,-4000,0)),(0,8000,0))
        self.assertEqual(decision['actions'],[])
        decision=nav.decide(state(pitch=30),(0,10000,100000))
        self.assertEqual(decision['actions'],[{'move':[0,-200]}])

    def test_queue_preserves_prefix_and_rejects_conflicts(self):
        with tempfile.TemporaryDirectory() as directory:
            queue=Path(directory)/'queue.json';prefix=[{'at':1,'key':'Return'}]
            queue.write_text(json.dumps(prefix))
            updated,batch=nav.append_batch(queue,prefix,[{'key':'w','hold':.08}],10,30)
            self.assertEqual(updated[:len(prefix)],prefix)
            self.assertEqual(json.loads(queue.read_text()),updated)
            self.assertGreaterEqual(batch[0]['at'],10.1)
            self.assertLessEqual(batch[0]['at']+batch[0]['hold'],10.8)
            queue.write_text(json.dumps(updated+[{'at':11,'key':'Escape'}]))
            before=queue.read_bytes()
            with self.assertRaises(ValueError):nav.append_batch(queue,updated,[{'key':'w','hold':.08}],10,30)
            self.assertEqual(queue.read_bytes(),before)

    def test_queue_refuses_long_holds_late_events_invalid_keys_and_symlinks(self):
        with tempfile.TemporaryDirectory() as directory:
            queue=Path(directory)/'queue.json';queue.write_text('[]')
            for actions,elapsed,end in (([{'key':'w','hold':1}],10,30),
                    ([{'key':'w','hold':.08}],29.5,30),
                    ([{'key':'Delete','hold':.08}],10,30),
                    ([{'move':[3000,0]}],10,30)):
                with self.assertRaises(ValueError):nav.append_batch(queue,[],actions,elapsed,end)
                self.assertEqual(queue.read_text(),'[]')
            alias=Path(directory)/'alias.json';alias.symlink_to(queue)
            with self.assertRaises(ValueError):nav.append_batch(alias,[],[{'key':'w','hold':.08}],10,30)

    def test_observation_tail_ignores_partial_line(self):
        with tempfile.TemporaryDirectory() as directory:
            path=Path(directory)/'observations.jsonl'
            valid={'at':1,'state':{'pid':123}}
            path.write_text(json.dumps(valid)+'\n{"at":2,"sta')
            self.assertEqual(nav.latest_observation(path),valid)


if __name__=='__main__':unittest.main()
