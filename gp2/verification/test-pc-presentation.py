"""Check PC presentation staging with the current local masters, without a package."""
from pathlib import Path
import runpy
import shutil
import subprocess
import tempfile
import unittest


HERE = Path(__file__).resolve().parent
BUILD = runpy.run_path(str(HERE.parent / "tools/beta2/build.py"))
CHECK = runpy.run_path(str(HERE / "debian-release.py"))["check_pc_presentation"]
MASTER = BUILD["GP1"]
PACKS = BUILD["PC_PRESENTATION"]
STAGE = BUILD["stage_pc_presentation"]


class PresentationTest(unittest.TestCase):
    def test_export(self):
        with tempfile.TemporaryDirectory() as folder:
            first = Path(folder)
            for name in (*PACKS, "scripts/prepare-dev.sh", "scripts/prepare-presentation.sh"):
                path = first / name
                path.parent.mkdir(exist_ok=True, parents=True)
                shutil.copyfile(MASTER / name, path)
            prepare = first / "scripts/prepare-dev.sh"
            original = prepare.read_bytes()
            manifest = first / "presentation.sha256"
            STAGE(first, False)
            self.assertEqual(prepare.read_bytes(), original)
            self.assertFalse(manifest.exists())
            self.assertRaises(ValueError, CHECK, first, MASTER)
            prepare.write_bytes(original + b"bash scripts/prepare-presentation.sh\n")
            self.assertRaises(ValueError, STAGE, first, True)
            prepare.write_bytes(original)
            menu = first / PACKS[0]
            menu.write_bytes(b"stale")
            self.assertRaises(ValueError, STAGE, first, True)
            self.assertEqual(prepare.read_bytes(), original)
            self.assertFalse(manifest.exists())
            shutil.copyfile(MASTER / PACKS[0], menu)
            STAGE(first, True)
            subprocess.run(["bash", "-n", prepare], check=True)
            CHECK(first, MASTER)
            expected = manifest.read_text()
            manifest.unlink()
            self.assertRaises(ValueError, CHECK, first, MASTER)
            (first / "scripts/prepare-presentation.sh").unlink()
            self.assertRaises(ValueError, CHECK, first, MASTER)
            manifest.write_text(expected)
            for name in PACKS:
                with self.subTest(name=name):
                    file = first / name
                    file.write_bytes(b"damaged")
                    self.assertRaises(subprocess.CalledProcessError, CHECK, first, MASTER)
                    digest = BUILD["digest"]
                    manifest.write_text(expected.replace(digest(MASTER / name), digest(file)))
                    self.assertRaises(ValueError, CHECK, first, MASTER)
                    manifest.write_text(expected)
                    shutil.copyfile(MASTER / name, file)
            CHECK(first, MASTER)


if __name__ == "__main__":
    unittest.main()
