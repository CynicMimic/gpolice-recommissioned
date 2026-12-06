import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from integrate_presentation import integrate,hooks,HEADER
class PresentationIntegration(unittest.TestCase):
    def fixture(self,p):
        s=HEADER+'\n'.join((old+'\n')*count for old,new,count in hooks());p.write_text(s);return s
    def test_complete_idempotent(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'recomp_fixture.c';self.fixture(p);report=integrate(Path(d));first=p.read_bytes();integrate(Path(d));self.assertEqual(first,p.read_bytes())
            self.assertEqual(sum(r['copies'] for r in report),sum(n for old,new,n in hooks()))
    def test_drift_never_writes(self):
        for damage in ('seam','header'):
            with tempfile.TemporaryDirectory() as d:
                p=Path(d)/'recomp_fixture.c';s=self.fixture(p).replace(hooks()[0][0] if damage=='seam' else HEADER,'UNKNOWN',1);p.write_text(s)
                with self.assertRaises(ValueError):integrate(Path(d))
                self.assertEqual(p.read_text(),s)
    def test_actual_lift(self):
        sources=[ROOT/'generated'/f'recomp_{i:04d}.c' for i in (25,45,50,51,53,64,65)]
        if not all(p.exists() for p in sources):self.skipTest('Generated sources unavailable')
        before={p:hashlib.sha256(p.read_bytes()).hexdigest() for p in sources}
        with tempfile.TemporaryDirectory() as d:
            temp=Path(d);generated=temp/'generated';generated.mkdir();(temp/'src').symlink_to(ROOT/'src',target_is_directory=True)
            for p in sources:shutil.copyfile(p,generated/p.name)
            integrate(generated);first={p.name:p.read_bytes() for p in generated.glob('*.c')};integrate(generated);self.assertEqual(first,{p.name:p.read_bytes() for p in generated.glob('*.c')})
            if shutil.which('cc'):subprocess.run(['cc','-std=c11','-fsyntax-only','-DRECOMP_X87_EXTENDED=1','-Werror=implicit-function-declaration','-Wno-overflow',
                '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),'-include',str(ROOT/'generated/recomp_funcs.h')]+[str(p) for p in generated.glob('*.c')],check=True)
        self.assertEqual(before,{p:hashlib.sha256(p.read_bytes()).hexdigest() for p in sources})
if __name__=='__main__':unittest.main()
