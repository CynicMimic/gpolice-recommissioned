import sys
from pathlib import Path
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from integrate_controls import integrate,hooks,strafe_hooks,archived_c055_hooks
class Hooks(unittest.TestCase):
    def fixture(self,path):
        source='#include "recomp_types.h"\n'+'\n'.join((old+'\n')*count for old,new,count in hooks()+strafe_hooks())
        path.write_text(source);return source
    def test_all_aliases_idempotent(self):
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/'recomp_test.c';self.fixture(path);report=integrate(Path(d));first=path.read_bytes()
            self.assertEqual(len(report),17);self.assertEqual(sum(r['copies'] for r in report),101)
            integrate(Path(d));self.assertEqual(path.read_bytes(),first)
    def test_archived_c055_does_not_stack_with_gunship_roll(self):
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/'recomp_old.c'
            source=self.fixture(path)
            for base, wrapper, count in archived_c055_hooks():
                if base not in source:
                    source+=(base+'\n')*count
                source=source.replace(base,wrapper)
            path.write_text(source)
            integrate(Path(d))
            result=path.read_text()
            self.assertNotIn('gp_controls_strafe_velocity',result)
            self.assertNotIn('gp_controls_strafe_cockpit',result)
            self.assertEqual(result.count('gp_controls_strafe_roll('),2)

    def test_unknown_missing_alias_refuses_without_writing(self):
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/'recomp_test.c';source=self.fixture(path)
            source=source.replace(hooks()[0][0],'unknown',1);path.write_text(source)
            with self.assertRaises(ValueError):integrate(Path(d))
            self.assertEqual(path.read_text(),source)
if __name__=='__main__':unittest.main()
