"""Exercise the launcher's settings selection with the target ELF and private files."""
import argparse
import contextlib
import hashlib
import io
import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'scripts'))
import play_native as launcher


class LauncherConfig(unittest.TestCase):
    def setUp(self):
        self.private = tempfile.TemporaryDirectory(prefix='gp-launch-')
        self.addCleanup(self.private.cleanup)
        self.root = Path(self.private.name).resolve()
        self.templates = self.root / 'config'
        self.templates.mkdir()
        for name in ('GPoliceNative.ini', 'GPoliceLegacy.ini'):
            shutil.copyfile(ROOT / 'config' / name, self.templates / name)
        self.live = self.root / 'build/GPoliceNative.ini'
        root = patch.object(launcher, 'ROOT', self.root)
        root.start()
        self.addCleanup(root.stop)

    def check(self, *flags):
        # Skip the disc and snapshot check. Run the real --check-config parser.
        result = io.StringIO()
        with patch.object(launcher, 'preflight', return_value={'binary': str(self.binary)}), \
             patch.object(sys, 'argv', ['play_native.py', '--check', *flags]), \
             contextlib.redirect_stdout(result):
            self.assertEqual(launcher.main(), 0)
        return json.loads(result.getvalue())

    def test_read_only_first_check(self):
        for flags, name in (([], 'GPoliceNative.ini'), (['--32', '--legacy'], 'GPoliceLegacy.ini')):
            result = self.check(*flags)
            self.assertEqual(result['config'], str(self.root / 'build' / name))
            template = self.templates / name
            self.assertEqual(result['config_checked'], str(template))
            self.assertEqual(result['config_sha256'], hashlib.sha256(template.read_bytes()).hexdigest())
        self.assertEqual(list(self.root.iterdir()), [self.templates])

    def test_invalid_template_never_installed(self):
        (self.templates / self.live.name).write_text('[Native]\nNotASetting = 42\n')
        with contextlib.redirect_stderr(io.StringIO()) as errors, self.assertRaises(SystemExit) as failure:
            self.check()
        self.assertEqual(failure.exception.code, 2)
        self.assertIn('NotASetting', errors.getvalue())
        with self.assertRaisesRegex(ValueError, 'NotASetting'):
            launcher.prepare_config(self.binary, None, False, False)
        self.assertEqual(list(self.live.parent.iterdir()), [])

    def test_existing_edits_and_explicit_override(self):
        launcher.prepare_config(self.binary, None, False, False)
        self.assertEqual(self.live.read_bytes(), (self.templates / self.live.name).read_bytes())
        edited = self.live.read_bytes() + b'\n; keep my settings\n'
        self.live.write_bytes(edited)
        (self.templates / self.live.name).unlink()
        _, checked, digest = launcher.prepare_config(self.binary, None, False, False)
        self.assertEqual(checked, self.live)
        self.assertEqual(digest, hashlib.sha256(edited).hexdigest())
        self.assertEqual(self.live.read_bytes(), edited)
        self.assertEqual(self.check('--legacy', '--config', str(self.live))['config_checked'], str(self.live))

    def test_missing_or_non_file_override(self):
        for path in (self.root / 'absent.ini', self.root):
            with self.assertRaises((OSError, ValueError)):
                launcher.prepare_config(self.binary, path, False, False)
        self.assertEqual(list(self.root.iterdir()), [self.templates])

    def test_missing_template_does_not_leave_an_empty_ini(self):
        (self.templates / self.live.name).unlink()
        with self.assertRaisesRegex(ValueError, 'template'):
            launcher.prepare_config(self.binary, None, False, False)
        self.assertFalse(self.live.parent.exists())

    def test_competing_first_launch(self):
        edited = (self.templates / self.live.name).read_bytes() + b'\n; first writer\n'

        def concurrent_install(source, destination):
            destination.write_bytes(edited)
            raise FileExistsError

        with patch.object(launcher.os, 'link', side_effect=concurrent_install):
            _, _, digest = launcher.prepare_config(self.binary, None, False, False)
        self.assertEqual(digest, hashlib.sha256(edited).hexdigest())
        self.assertEqual(self.live.read_bytes(), edited)
        self.assertEqual(list(self.live.parent.iterdir()), [self.live])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', type=Path, required=True)
    LauncherConfig.binary = parser.parse_args().binary.resolve(strict=True)
    unittest.main(argv=[sys.argv[0]])
