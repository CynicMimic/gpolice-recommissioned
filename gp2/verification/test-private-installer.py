#!/usr/bin/env python3
"""Exercise the private Debian stamp and the public default without installing either."""
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
TOOLS = HERE.parent / "tools/beta2"
BUILD = runpy.run_path(str(TOOLS / "build.py"))
VERIFY = runpy.run_path(str(HERE / "debian-release.py"))["verify"]
REVISION = "0123456789abcdef" * 2 + "01234567"


class InstallerTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.work = Path(tmp.name)
        self.lib = self.work / "package/usr/share/gpolice-recommissioned"
        self.upload = self.work / "output"
        self.lib.mkdir(parents=True)
        self.upload.mkdir()
        self.setup = self.lib / "setup.py"
        self.pin = self.lib / "private-beta3.commit"
        shutil.copyfile(TOOLS / "setup.py", self.setup)

    def stage(self, revision):
        return BUILD["installer_files"](self.work / "package", self.lib, self.upload, revision)

    def load(self):
        imports = [str(HERE.parent), str(HERE.parents[1] / "gp1/scripts"),
                   str(HERE.parents[1] / "gp1/packaging"), str(TOOLS)]
        with patch.object(sys, "path", imports + sys.path):
            return runpy.run_path(str(self.setup))

    def test_default(self):
        self.assertEqual(self.stage(None), BUILD["PACKAGE"])
        self.assertFalse(self.pin.exists())
        for name in ["INSTALL.md", "install-beta-2.sh"]:
            self.assertEqual((TOOLS / name).read_bytes(), (self.upload / name).read_bytes())
        self.assertEqual((TOOLS / "control").read_bytes(), (self.work / "package/DEBIAN/control").read_bytes())
        self.assertEqual(self.load()["installation_metadata"](None, False, {}),
                         dict(version="0.2.0-beta.2", beta=2, gp1=True, gp2=False, editor=False, sounds={}))
        self.pin.write_text(REVISION + "\n")
        with self.assertRaisesRegex(ValueError, "Unexpected private"):
            self.load()

    def test_private(self):
        package = self.stage(REVISION)
        setup = self.load()
        self.assertEqual(self.pin.read_text(), REVISION + "\n")
        self.assertIn(package, (self.upload / "install-beta-3.sh").read_text())
        self.assertIn("Do not distribute", (self.upload / "INSTALL.md").read_text())
        for pal, editor in [(None, False), (True, False), (True, True)]:
            self.assertEqual(setup["installation_metadata"](pal, editor, {"gp1": True}),
                             dict(version="0.3.0-beta.3.pre1", beta=3, gp1=True, gp2=bool(pal),
                                  editor=editor, sounds={"gp1": True}, private=True, source_commit=REVISION))
        subprocess.run(["sh", "-n", self.upload / "install-beta-3.sh"], check=True)

    def test_wrong_or_missing_marker(self):
        self.stage(REVISION)
        for value in (None, "", REVISION, "1234\n", "a" * 40 + "\n", REVISION + "\n\n"):
            with self.subTest(value=value):
                if value is None:
                    self.pin.unlink()
                else:
                    self.pin.write_text(value)
                with self.assertRaisesRegex(ValueError, "Invalid private"):
                    self.load()

    def test_setup_without_stamp(self):
        self.setup.write_text("SOURCE_COMMIT = ''\n")
        with self.assertRaisesRegex(ValueError, "setup stamp"):
            self.stage(REVISION)

    def test_invalid_revisions(self):
        for value in ("HEAD", "0123456", "A" * 40, "0" * 40, REVISION + "\n"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                BUILD["private_source"](self.work, value)

    def test_missing_shared(self):
        result = subprocess.CompletedProcess([], 0, "commit\n")
        with patch.object(subprocess, "run", return_value=result), self.assertRaisesRegex(ValueError, "shared"):
            BUILD["private_source"](self.work, REVISION)

    def test_python310_patch_fits_this_source(self):
        # build.py applies it without fuzz, so an edit near a changed line stops the package.
        patch_file = TOOLS / "python310.patch"
        root = HERE.parents[1]
        names = [line.split("\t")[0][6:].strip() for line in patch_file.read_text().splitlines() if line.startswith("--- a/")]
        for name in names:
            (self.work / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(root / name, self.work / name)
        done = subprocess.run(["patch", "--batch", "--no-backup-if-mismatch", "--fuzz=0", "-s", "-p1", "-d", self.work,
                               "-i", patch_file], capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stdout)
        for name in names:
            source = (self.work / name).read_text()
            compile(source, name, "exec")
            self.assertNotIn("hashlib.file_digest", source, name)

    def test_version_order(self):
        self.stage(REVISION)
        data = (self.work / "package/DEBIAN/control").read_text().splitlines()
        version, = [line.split()[1] for line in data if line.startswith("Version: ")]
        subprocess.run(["dpkg", "--compare-versions", "0.2.0~beta.2-1", "lt", version], check=True)
        subprocess.run(["dpkg", "--compare-versions", version, "lt", "0.3.0~beta.3-1"], check=True)

    def test_incomplete_rehearsal(self):
        package = self.stage(REVISION)
        (self.upload / package).touch()
        for name in ("SHA256SUMS", "gp1-remastered-sound.zip", "gp2-remastered-sound.zip"):
            (self.upload / name).touch()
        with self.assertRaisesRegex(ValueError, "Unexpected or missing"):
            VERIFY(self.upload)
        with self.assertRaisesRegex(ValueError, "Incomplete checksums"):
            VERIFY(self.upload, private_beta3=REVISION)
        (self.upload / "unapproved.zip").touch()
        with self.assertRaisesRegex(ValueError, "Unexpected or missing"):
            VERIFY(self.upload, private_beta3=REVISION)


if __name__ == "__main__":
    unittest.main()
