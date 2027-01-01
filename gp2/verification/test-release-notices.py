#!/usr/bin/env python3
"""Check source and Debian notice staging in private scratch space, without installing."""
from pathlib import Path
import runpy
import shutil
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
CHECKOUT = HERE.parents[1]
TOOLS = HERE.parent / "tools/beta2"
STAGE = runpy.run_path(str(TOOLS / "build.py"))["stage_notices"]
CHECK = runpy.run_path(str(HERE / "debian-release.py"))["check_distribution_files"]


class SharedTest(unittest.TestCase):
    def test_inventory(self):
        stage = runpy.run_path(str(TOOLS / "build.py"))["stage_shared"]
        check = runpy.run_path(str(HERE / "debian-release.py"))["check_shared_files"]
        with tempfile.TemporaryDirectory() as directory:
            tree = Path(directory)
            stage(tree)
            check(tree, CHECKOUT)
            extra = tree / "shared/private-test.txt"
            extra.write_text("Never distribute")
            with self.assertRaisesRegex(ValueError, "shared source inventory"):
                check(tree, CHECKOUT)
            extra.unlink()
            target = tree / "shared/stick_force.c"
            target.write_text("Earlier implementation")
            with self.assertRaisesRegex(ValueError, "stale shared source"):
                check(tree, CHECKOUT)
            target.unlink()
            with self.assertRaisesRegex(ValueError, "shared source inventory"):
                check(tree, CHECKOUT)


class NoticeTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.docs = self.root / "usr/share/doc/gpolice-recommissioned"
        self.lib = self.root / "usr/share/gpolice-recommissioned"
        self.tree = self.lib / "source"
        self.names = (TOOLS / "notice-files.txt").read_text().splitlines()
        self.assertTrue({"LICENSE.md", "CREDITS.md", "shared/smaa/LICENSE.txt",
                         "shared/SubtitleFace-LICENSE.txt", "gp1/assets/controllers/LICENSE",
                         "gp1/third_party/pcrecomp/LICENSE", "gp1/third_party/pcrecomp/NOTICE",
                         "gp1/third_party/pcrecomp/LICENSES/blast-zlib.txt",
                         "gp2/examples/projects/Night Shift/Credits/licences.txt"} <= set(self.names))
        for name in self.names:
            target = self.tree / name
            target.parent.mkdir(exist_ok=True, parents=True)
            shutil.copyfile(CHECKOUT / name, target)

    def test_source(self):
        STAGE(self.tree, self.docs, True)
        text = (self.docs / "copyright").read_bytes()
        for name in ["NOTICES.md", *self.names]:
            self.assertIn((self.tree / name).read_bytes(), text)
        for name in self.names:
            with self.subTest(name=name):
                target = self.tree / name
                target.write_bytes(b"old")
                with self.assertRaisesRegex(ValueError, "stale installer notice"):
                    STAGE(self.tree, self.docs, True)
                shutil.copyfile(CHECKOUT / name, target)

    def test_historical(self):
        for name in ("LICENSE.md", "CREDITS.md"):
            (self.tree / name).unlink()
        with self.assertRaisesRegex(ValueError, "LICENSE.md"):
            STAGE(self.tree, self.docs, True)
        STAGE(self.tree, self.docs, False)
        for name in ("LICENSE.md", "CREDITS.md"):
            self.assertEqual((self.tree / name).read_bytes(), (CHECKOUT / name).read_bytes())

    def test_distribution(self):
        wheels = self.lib / "wheels"
        wheels.mkdir()
        for line in (TOOLS / "wheels.sha256").read_text().splitlines():
            _, name = line.split()
            source = HERE.parent / ".local/beta2-build/wheels" / name
            if not source.exists():
                source = CHECKOUT / ".local/toolchain/python-wheels" / name
            shutil.copyfile(source, wheels / name)
        STAGE(self.tree, self.docs, True)
        CHECK(self.root, CHECKOUT)
        extra = wheels / "extra.whl"
        extra.write_bytes(b"unexpected")
        with self.assertRaisesRegex(ValueError, "wheel inventory"):
            CHECK(self.root, CHECKOUT)
        extra.unlink()
        (wheels / name).write_bytes(b"stale")
        with self.assertRaisesRegex(ValueError, "stale build wheel"):
            CHECK(self.root, CHECKOUT)
        shutil.copyfile(source, wheels / name)
        (self.docs / "copyright").write_bytes(b"incomplete")
        with self.assertRaisesRegex(ValueError, "Incomplete package copyright"):
            CHECK(self.root, CHECKOUT)
        # Matching two altered copies is insufficient. Compare to the checkout.
        STAGE(self.tree, self.docs, True)
        credits = self.tree / "CREDITS.md"
        copy = self.docs / "copyright"
        copy.write_bytes(copy.read_bytes().replace(credits.read_bytes(), b"shortened"))
        credits.write_bytes(b"shortened")
        with self.assertRaisesRegex(ValueError, "CREDITS.md"):
            CHECK(self.root, CHECKOUT)


if __name__ == "__main__":
    unittest.main()
