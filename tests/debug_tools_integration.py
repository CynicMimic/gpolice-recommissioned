import hashlib,shutil,sys,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'scripts'))
from integrate_debug_tools import hooks,integrate
class Integration(unittest.TestCase):
 def test_guards_and_idempotence(self):
  with tempfile.TemporaryDirectory() as d:
   p=Path(d)/'recomp_fixture.c';original='#include "recomp_types.h"\n'+'\n'.join((a+'\n')*n for a,b,n in hooks());p.write_text(original)
   self.assertEqual(sum(r['copies'] for r in integrate(Path(d))),43);first=p.read_bytes();integrate(Path(d));self.assertEqual(p.read_bytes(),first)
   for bad in (original.replace(hooks()[0][0],'bad'),original.replace('recomp_types.h','bad.h')):
    p.write_text(bad)
    with self.assertRaises(ValueError):integrate(Path(d))
    self.assertEqual(p.read_text(),bad)
 def test_actual_lift(self):
  paths=[ROOT/'generated'/f'recomp_{i:04d}.c' for i in (26,27,50,64)]
  if not all(p.exists() for p in paths):self.skipTest('No local generated lift')
  before=[hashlib.sha256(p.read_bytes()).hexdigest() for p in paths]
  with tempfile.TemporaryDirectory() as d:
   for p in paths:shutil.copyfile(p,Path(d)/p.name)
   self.assertEqual(sum(r['copies'] for r in integrate(Path(d))),43)
  self.assertEqual(before,[hashlib.sha256(p.read_bytes()).hexdigest() for p in paths])
if __name__=='__main__':unittest.main()
