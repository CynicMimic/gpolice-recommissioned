import hashlib
import shutil
import sys
from pathlib import Path
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from integrate_camera_tools import integrate,hooks
class CameraHooks(unittest.TestCase):
    def fixture(self,path):
        s='#include "recomp_types.h"\n'+'\n'.join((old+'\n')*count for old,new,count in hooks())
        path.write_text(s);return s
    def test_complete_idempotent_and_composed(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'recomp_fixture.c';self.fixture(p);r=integrate(Path(d));first=p.read_bytes()
            self.assertEqual(sum(x['copies'] for x in r),223)
            self.assertEqual(first.count(b'gp_camera_tools_hide_cockpit()'),36)
            integrate(Path(d));self.assertEqual(first,p.read_bytes())
    def test_previous_cockpit_guard_upgrades_idempotently(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'recomp_fixture.c';self.fixture(p);integrate(Path(d))
            expected=p.read_bytes()
            p.write_bytes(expected.replace(b'gp_camera_tools_hide_cockpit()',b'gp_camera_tools_active()'))
            integrate(Path(d));self.assertEqual(p.read_bytes(),expected)
            integrate(Path(d));self.assertEqual(p.read_bytes(),expected)
    def test_unknown_alias_and_bad_header_never_write(self):
        for bad in ('alias','header'):
            with tempfile.TemporaryDirectory() as d:
                p=Path(d)/'recomp_fixture.c';s=self.fixture(p)
                s=s.replace(hooks()[0][0],'UNKNOWN',1) if bad=='alias' else s.replace('#include "recomp_types.h"','UNKNOWN')
                p.write_text(s)
                with self.assertRaises(ValueError):integrate(Path(d))
                self.assertEqual(p.read_text(),s)
    def test_current_lift_in_disposable_copy(self):
        paths=[ROOT/'generated'/f'recomp_{n:04d}.c' for n in (39,50,66)]
        if not all(p.exists() for p in paths):self.skipTest('Current generated lift not present')
        before={p:hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}
        with tempfile.TemporaryDirectory() as d:
            for p in paths:shutil.copyfile(p,Path(d)/p.name)
            r=integrate(Path(d));self.assertEqual(sum(x['copies'] for x in r),223)
            first={p.name:p.read_bytes() for p in Path(d).glob('*.c')};integrate(Path(d))
            self.assertEqual(first,{p.name:p.read_bytes() for p in Path(d).glob('*.c')})
        self.assertEqual(before,{p:hashlib.sha256(p.read_bytes()).hexdigest() for p in paths})
if __name__=='__main__':unittest.main()
