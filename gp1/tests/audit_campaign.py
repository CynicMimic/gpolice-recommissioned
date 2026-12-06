#!/usr/bin/env python3
"""Boundary/regression tests for the read-only campaign census."""
import importlib.util
import json
from pathlib import Path
import struct
import tempfile
import unittest

spec = importlib.util.spec_from_file_location('audit_campaign', Path(__file__).resolve().parents[1] / 'scripts/audit_campaign.py')
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)


def rda(values):
    return b'RDA2   \0' + struct.pack('<II', len(values), 0) + struct.pack('<' + str(len(values)) + 'I', *values)


def rdr(name=b'RES.RDT', count=1):
    return b'RDR2   \0' + struct.pack('<I', count) + name.ljust(64, b'\0')


def resource(payload=b'abcd', relocations=()):
    return {'RES.RDT': struct.pack('<5I', 5, len(payload), 0, 0, len(relocations)) + payload +
            struct.pack('<' + str(len(relocations)) + 'I', *relocations)}


def mob():
    b = bytearray(44)
    struct.pack_into('<3H', b, 0, 0, 0, 1)
    struct.pack_into('<I', b, 16, 20)
    struct.pack_into('<I', b, 20, 24)
    struct.pack_into('<4BII', b, 24, 0, 0, 0, 1, 40, 36)
    struct.pack_into('<II', b, 36, 40, 12)
    return b


class CampaignTests(unittest.TestCase):
    def script(self, data):
        return a.mission_script(data, [str(i) for i in range(25)], [str(i) for i in range(41)])

    def test_rda_exact_span_and_count(self):
        self.assertEqual(a.table(rda([0, 5, 257])), (0, 5, 257))
        for data in [rda([5])[:-1], rda([5]) + b'x', rda([]), b'bad']:
            with self.subTest(data=data), self.assertRaises(a.FormatError):
                a.table(data)

    def test_rdr_rejects_path_escape_and_duplicate(self):
        self.assertEqual(a.container_names(rdr()), ['RES.RDT'])
        for name in [b'../RES.RDT', b'/tmp/a.RDT', b'RES\\evil.RDT', b'x' * 64]:
            with self.subTest(name=name), self.assertRaises(a.FormatError):
                a.container_names(rdr(name))
        with self.assertRaises(a.FormatError):
            a.container_names(rdr(count=2) + b'res.rdt'.ljust(64, b'\0'))

    def test_rdi_ids_and_unanalysed_tail(self):
        b = b'RDI2   \0' + struct.pack('<III', 1, 0, 0) + struct.pack('<I', 0) + b'RDA M1'.ljust(45, b'\0')
        self.assertEqual(a.catalog_names(b + b'tail'), (['RDA M1'], 4))
        with self.assertRaises(a.FormatError):
            a.catalog_names(b[:20] + struct.pack('<I', 1) + b[24:])

    def test_locator_zero_offset_record_is_real(self):
        meta, payload = a.decode_record(5, resource())
        self.assertEqual(meta['record_offset'], 0)
        self.assertEqual(payload, b'abcd')

    def test_locator_absent_selector_and_tag(self):
        for locator in [0, 1, 257, 9, 6, 0xffffffff]:
            with self.subTest(locator=locator), self.assertRaises(a.FormatError):
                a.decode_record(locator, resource())

    def test_record_payload_and_relocation_bounds(self):
        for data in [resource()['RES.RDT'][:-1], struct.pack('<5I', 5, 0xffffffff, 0, 0, 0),
                     resource(relocations=(1,))['RES.RDT'], resource(relocations=(0, 0))['RES.RDT']]:
            with self.subTest(data=data), self.assertRaises(a.FormatError):
                a.decode_record(5, {'RES.RDT': data})
        self.assertEqual(a.decode_record(5, resource(relocations=(0,)))[0]['relocation_count'], 1)

    def test_locator_header_must_match(self):
        b = bytearray(resource()['RES.RDT'])
        struct.pack_into('<I', b, 0, 9)
        with self.assertRaises(a.FormatError):
            a.decode_record(5, {'RES.RDT': b})

    def test_wrong_original_cannot_supply_address_tables(self):
        with self.assertRaises(a.FormatError):
            a.OriginalImage(b'MZ' + b'\0' * 100)

    def test_command_census_is_not_execution(self):
        result = self.script(mob())
        self.assertEqual(result['command_counts'], {'12': 1})
        self.assertEqual(result['event_count'], 1)
        self.assertNotIn('completed', result)

    def test_invalid_event_and_command_ranges(self):
        cases = []
        for offset, value in [(16, 9999), (20, 9999), (32, 9999), (36, 9999), (40, 41)]:
            b = mob(); struct.pack_into('<I', b, offset, value); cases.append(b)
        b = mob(); b[26] = 25; cases.append(b)
        for b in cases:
            with self.subTest(data=b), self.assertRaises(a.FormatError):
                self.script(b)

    def test_object_cycle_cannot_loop(self):
        b = mob()
        struct.pack_into('<H', b, 0, 2)
        struct.pack_into('<I', b, 8, 24)
        struct.pack_into('<I', b, 24, 24)
        with self.assertRaises(a.FormatError):
            self.script(b)

    def test_duplicate_event_cannot_count_twice(self):
        b = mob(); struct.pack_into('<H', b, 4, 2)
        struct.pack_into('<I', b, 24, 24)
        with self.assertRaises(a.FormatError):
            self.script(b)

    def test_inclusive_ranges_are_lossless(self):
        values = [1, 2, 3, 5, 9, 10, 10]
        ranges = a.id_ranges(values)
        self.assertEqual(ranges, [[1, 3], [5, 5], [9, 10]])
        self.assertEqual([x for lo, hi in ranges for x in range(lo, hi + 1)], sorted(set(values)))

    def test_probe_name_cannot_assert_mission_identity(self):
        state = {'mission_root_stable': True, 'mission_root_5321e8': '0x1000', 'mission_objects': [],
                 'mission_events': [{'index': 0, 'event': '0x1018', 'id': 0, 'condition': 0}],
                 'player_cached_position_i32': [1, 2, 3], 'pause_532494': 1,
                 'objectives_completed_5321b8': '0x0', 'mission_accomplished_5321a0': 0}
        mission = {'key': 'M2', 'script': self.script(mob()), 'runtime_status': 'untested'}
        report = {'missions': [mission]}
        with tempfile.TemporaryDirectory(prefix='pretend-M1-') as folder:
            p = Path(folder)
            (p / 'result.json').write_text(json.dumps({'binary_sha256': '0' * 64, 'elapsed': 3, 'returncode_before_cleanup': None}))
            (p / 'observations.jsonl').write_text(json.dumps({'at': 2, 'state': state}) + '\n')
            result = a.apply_probe(report, p)
            self.assertEqual(result['missions'][0]['mission'], 'M2')
            self.assertEqual(mission['runtime_status'], 'loaded_observed')
            state['mission_events'][0]['id'] = 1
            (p / 'observations.jsonl').write_text(json.dumps({'at': 2, 'state': state}) + '\n')
            with self.assertRaises(a.FormatError):
                a.apply_probe(report, p)

    def test_shared_layout_needs_stable_matching_original_selector(self):
        state={'mission_root_stable':True,'mission_root_5321e8':'0x1000','mission_objects':[],
            'mission_events':[{'index':0,'event':'0x1018','id':0,'condition':0}],
            'player_cached_position_i32':[1,2,3],'pause_532494':0,
            'objectives_completed_5321b8':'0x0','mission_accomplished_5321a0':0}
        report={'missions':[{'key':key,'selector_slots':[slot],'script':self.script(mob()),'runtime_status':'untested'}
                            for key,slot in [('T1',35),('T3',37)]]}
        with tempfile.TemporaryDirectory() as folder:
            p=Path(folder);(p/'result.json').write_text(json.dumps({'binary_sha256':'0'*64,'elapsed':3,'returncode_before_cleanup':None}))
            for selector,stable,expected in [(None,None,None),(37,False,None),(34,True,None),(37,True,'T3')]:
                sample=dict(state)
                if selector is not None:sample.update(mission_selector_509e88=selector,mission_selector_stable=stable)
                (p/'observations.jsonl').write_text(json.dumps({'at':2,'state':sample})+'\n')
                if expected:self.assertEqual(a.apply_probe(report,p)['missions'][0]['mission'],expected)
                else:
                    with self.assertRaises(a.FormatError):a.apply_probe(report,p)


if __name__ == '__main__':
    unittest.main()
