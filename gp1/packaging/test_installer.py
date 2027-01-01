"""Regression checks for source selection, destination prompts and save protection."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "scripts"))
import disc_source
import linux_install as setup


class InstallerTests(unittest.TestCase):
    def test_detect_images_and_matching_cue_with_spaces(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            raw = folder / "Disc One.BIN"
            raw.touch()
            cue = folder / "Disc.CuE"
            cue.write_text('FILE "Disc One.BIN" BINARY\n')
            self.assertEqual(list(disc_source.images(folder)), [cue, raw])
            self.assertEqual(disc_source.cue_image(cue), raw)
            cue.write_text('FILE "../unrelated.bin" BINARY\n')
            with self.assertRaises(ValueError):
                disc_source.cue_image(cue)

    def test_receipt_and_folder_boundaries(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "unrelated").touch()
            with self.assertRaises(ValueError):
                setup.inspect_target(root)
            link = root / "alias"
            link.symlink_to(root)
            with self.assertRaises(ValueError):
                setup.inspect_target(link / "new")
            with patch("builtins.input", side_effect=[str(root), ""]):
                self.assertEqual(setup.choose_target(None), root / "G-Police")

    def test_default_and_custom(self):
        self.assertEqual(setup.DEFAULT, Path("/Games/G-Police"))
        with patch.object(setup, "inspect_target", side_effect=lambda p: p), patch("builtins.input", return_value=""):
            self.assertEqual(setup.choose_target(None), Path("/Games/G-Police"))
        with tempfile.TemporaryDirectory() as tmp:
            custom = Path(tmp) / "My Games" / "G-Police"
            with patch("builtins.input", side_effect=["c", str(custom)]):
                self.assertEqual(setup.choose_target(None), custom)
            with patch("builtins.input", return_value="q"), self.assertRaises(SystemExit):
                setup.choose_target(None)

    def test_locks_prevent_concurrent_changes(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            with setup.exclusive(root), self.assertRaises(ValueError), setup.exclusive(root):
                self.fail("Acquired a second exclusive lock")

    def test_protected_default_creates_only_the_new_game_folder_as_user(self):
        with tempfile.TemporaryDirectory() as tmp:
            games = Path(tmp) / "Games"
            target = games / "G-Police"
            with patch.object(setup, "DEFAULT", target), patch.object(Path, "mkdir", side_effect=PermissionError), \
                 patch.object(setup.shutil, "which", return_value="/usr/bin/sudo"), patch.object(subprocess, "run") as elevated:
                setup.create_destination(target)
                self.assertEqual([c.args[0] for c in elevated.call_args_list], [
                    ["sudo", "mkdir", "-m", "755", "--", games],
                    ["sudo", "mkdir", "-m", "700", "--", target],
                    ["sudo", "chown", "--", f"{os.getuid()}:{os.getgid()}", target]])
                elevated.reset_mock()
                with self.assertRaisesRegex(ValueError, "writable custom destination"):
                    setup.create_destination(Path(tmp) / "custom")
                elevated.assert_not_called()

    def test_save_retention_and_unrelated_files(self):
        for erase in (True, False):
            with self.subTest(erase=erase), tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                state = root / ".gpolice"
                release = state / "runtime-test"
                release.mkdir(parents=True)
                (state / "identity").write_text(setup.MARKER)
                (state / "current").symlink_to(release.name)
                file = root / "local/play-saves/campaign.sav"
                file.parent.mkdir(parents=True)
                file.write_bytes(b"progress")
                (root / "GPoliceNative.ini").write_text("settings")
                (root / "keep-me").touch()
                (root / "Play-G-Police.sh").write_text(setup.PLAY)
                with patch.object(setup, "BUNDLE", release), patch.dict(os.environ, {"XDG_DATA_HOME": tmp}), \
                     patch("builtins.input", side_effect=["yes", "yes" if erase else ""]):
                    setup.uninstall(root)
                self.assertFalse(release.exists())
                self.assertTrue((root / "keep-me").exists())
                self.assertEqual(file.exists(), not erase)
                self.assertEqual((root / "GPoliceNative.ini").exists(), not erase)

    def test_failed_reinstall_preserves_active_runtime_settings_and_campaign(self):
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            root = work / "existing game"
            state = root / ".gpolice"
            previous = state / "runtime-last"
            previous.mkdir(parents=True)
            (state / "identity").write_text(setup.MARKER)
            (state / "current").symlink_to(previous.name)
            ini = root / "GPoliceNative.ini"
            ini.write_text("player configuration")
            save = root / "local/play-saves/campaign.sav"
            save.parent.mkdir(parents=True)
            save.write_bytes(b"player progress")
            bundle = work / "source"
            (bundle / "scripts").mkdir(parents=True)
            (bundle / "scripts/build_game.sh").write_text("echo 'Interrupted test build'\nexit 23\n")
            args = SimpleNamespace(source=None, media_dir=work, target=str(root))
            with patch.object(setup, "BUNDLE", bundle), patch.object(setup, "choose_source"), \
                 self.assertRaisesRegex(ValueError, "Build failed"):
                setup.install(args)
            self.assertEqual(setup.active_release(state), previous)
            self.assertIn("Interrupted test build", (state / "setup.log").read_text())
            self.assertEqual(ini.read_text(), "player configuration")
            self.assertEqual(save.read_bytes(), b"player progress")

    def test_packager_refuses_source_it_cannot_build(self):
        with tempfile.TemporaryDirectory() as tmp:
            done = subprocess.run([sys.executable, "-B", HERE / "package.py", HERE.parent, tmp, Path(tmp) / "out"],
                                  capture_output=True, text=True)
            self.assertNotEqual(done.returncode, 0)
            self.assertIn("gp2/tools/beta2/build.py", done.stderr)
            self.assertFalse((Path(tmp) / "out").exists())

    def test_help_and_unknown_option(self):
        shell = HERE / "install-linux.sh.in"
        self.assertIn("/Games/G-Police", subprocess.check_output(["bash", shell, "--help"], text=True))
        bad = subprocess.run(["bash", shell, "--unknown"], capture_output=True, text=True)
        self.assertNotEqual(bad.returncode, 0)
        self.assertIn("Unknown option", bad.stderr)

    def test_package_check_detects_old_cmake_broken_venv_and_missing_cd_tools(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)
            for name in ("uname", "env", "dirname", "mkdir", "mktemp", "rm", "realpath", "chown",
                         "bash", "sh", "make", "flock", "tar", "gzip"):
                (path / name).symlink_to(shutil.which(name))
            (path / "isoinfo").symlink_to("/bin/true")
            # Simulate a broken pip seed and an unavailable SDL_ttf link library.
            for name, body in {
                "cmake": "echo 'cmake version 3.19.8'",
                "python3": '[[ $1 != - ]]',
                "cc": '[[ " $* " != *" -l:libSDL2_ttf-2.0.so.0 "* ]]',
            }.items():
                tool = path / name
                tool.write_text("#!/bin/bash\n" + body + "\n")
                tool.chmod(0o755)
            checked = subprocess.run(["/bin/bash", HERE / "install-linux.sh.in", "--check", "--source", "/dev/sr0"],
                                     env=dict(os.environ, PATH=tmp), capture_output=True, text=True)
            self.assertEqual(checked.returncode, 1)
            packages = checked.stdout.splitlines()[0].removeprefix("Missing dependencies: ").split()
            self.assertCountEqual(packages, ["coreutils", "python3-venv", "cmake", "libsdl2-ttf-dev", "binutils", "cdparanoia"])
            self.assertNotIn("sudo apt-get", checked.stdout)


if __name__ == "__main__":
    unittest.main()
