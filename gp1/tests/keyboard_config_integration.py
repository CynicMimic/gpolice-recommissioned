import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from integrate_keyboard_config import integrate,OLD,HEADER
class KeyboardIntegration(unittest.TestCase):
    def test_idempotent_and_one_hook(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'recomp_fixture.c';p.write_text(HEADER+OLD+'\n')
            self.assertEqual(integrate(Path(d))['copies'],1);first=p.read_bytes()
            integrate(Path(d));self.assertEqual(first,p.read_bytes())
            self.assertEqual(first.count(b'gp_keyboard_config_loaded()'),1)
    def test_unknown_alias_and_header_never_write(self):
        for s in (HEADER,HEADER+OLD+OLD,OLD):
            with tempfile.TemporaryDirectory() as d:
                p=Path(d)/'recomp_fixture.c';p.write_text(s)
                with self.assertRaises(ValueError):integrate(Path(d))
                self.assertEqual(p.read_text(),s)
    def test_current_lift_disposable_syntax_and_preservation(self):
        source=ROOT/'generated/recomp_0022.c'
        if not source.exists():self.skipTest('Existing generated lift not present')
        before=hashlib.sha256(source.read_bytes()).hexdigest()
        with tempfile.TemporaryDirectory() as d:
            scratch=Path(d);generated=scratch/'generated';generated.mkdir()
            (scratch/'src').symlink_to(ROOT/'src',target_is_directory=True)
            p=generated/source.name;shutil.copyfile(source,p);integrate(generated)
            first=p.read_bytes();integrate(generated);self.assertEqual(first,p.read_bytes())
            if shutil.which('cc'):
                subprocess.run(['cc','-std=c11','-fsyntax-only','-DRECOMP_X87_EXTENDED=1',
                    '-DRECOMP_STRICT_DISPATCH=1','-Werror=implicit-function-declaration','-Wno-overflow',
                    '-I'+str(ROOT/'third_party/pcrecomp/runtime/recomp32'),
                    '-include',str(ROOT/'generated/recomp_funcs.h'),str(p)],check=True)
        self.assertEqual(before,hashlib.sha256(source.read_bytes()).hexdigest())
if __name__=='__main__':unittest.main()
