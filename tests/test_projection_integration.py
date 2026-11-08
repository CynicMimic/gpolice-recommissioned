#!/usr/bin/env python3
import argparse
import importlib.util
from pathlib import Path
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('projection_integrator',ROOT/'scripts/integrate_projection.py')
projection=importlib.util.module_from_spec(spec);spec.loader.exec_module(projection)
EXE=None
class Integration(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory(prefix='gpolice-projection-');self.directory=Path(self.temp.name)
        self.file=self.directory/'recomp_0001.c'
        self.block=projection.OLD+'\n    eax = 0x00080000u;\n    ecx=gp_world_camera(esp,ecx);\n'+\
            '    RECOMP_CALL(sub_00492610); /* 0x00469F62: call 0x492610 */\n    gp_camera_tools_end();'
        self.file.write_text('#include "recomp_types.h"\n'+'\n'.join([self.block]*6))
    def tearDown(self):self.temp.cleanup()
    def test_idempotent_and_preserves_adjacent_owners(self):
        before=self.file.read_text();projection.integrate(EXE,self.directory,True);self.assertEqual(before,self.file.read_text())
        self.assertEqual(projection.integrate(EXE,self.directory)['copies'],6);after=self.file.read_text()
        self.assertEqual(after.count('gp_world_camera'),6);self.assertEqual(after.count('gp_camera_tools_end'),6)
        self.assertEqual(projection.integrate(EXE,self.directory)['changed_files'],0);self.assertEqual(after,self.file.read_text())
    def test_missing_alias_is_atomic(self):
        self.file.write_text(self.file.read_text().replace(projection.OLD,'',1));before=self.file.read_text()
        with self.assertRaisesRegex(ValueError,'aliases'):projection.integrate(EXE,self.directory)
        self.assertEqual(before,self.file.read_text())
    def test_partial_own_integration_is_rejected(self):
        projection.integrate(EXE,self.directory);self.file.write_text(self.file.read_text().replace('gp_projection_adjust_focal(eax)','gp_projection_adjust_focal(eax+1)',1))
        before=self.file.read_text()
        with self.assertRaisesRegex(ValueError,'Partial'):projection.integrate(EXE,self.directory)
        self.assertEqual(before,self.file.read_text())
    def test_header_failure_is_atomic(self):
        self.file.write_text(self.file.read_text().replace('#include "recomp_types.h"',''));before=self.file.read_text()
        with self.assertRaisesRegex(ValueError,'header'):projection.integrate(EXE,self.directory)
        self.assertEqual(before,self.file.read_text())
    def test_wrong_original_is_rejected(self):
        bad=self.directory/'wrong.exe';bad.write_bytes(b'wrong');before=self.file.read_text()
        with self.assertRaisesRegex(ValueError,'Unsupported'):projection.integrate(bad,self.directory)
        self.assertEqual(before,self.file.read_text())
if __name__=='__main__':
    ap=argparse.ArgumentParser();ap.add_argument('--exe',type=Path,required=True);args,rest=ap.parse_known_args();EXE=args.exe
    unittest.main(argv=[__file__]+rest)
