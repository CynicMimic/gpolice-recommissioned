#!/usr/bin/env python3
"""The Linux installers carry every HD file (AGENTS.md), checked without a disc or a build."""
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile
import types
import unittest
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
GP2 = HERE.parent
TOOLS = GP2 / "tools/beta2"
BUILD = runpy.run_path(str(TOOLS / "build.py"))
PROGRAMS = ("woj-native-mission", "gped-player", "gped-routes", "libgped-preview.so")


def setup_module():
    paths = [str(GP2), str(GP2.parent / "gp1/scripts"), str(GP2.parent / "gp1/packaging"), str(TOOLS)]
    with patch.object(sys, "path", paths + sys.path):
        module = types.ModuleType("beta_setup")
        module.__file__ = str(TOOLS / "setup.py")
        exec(compile((TOOLS / "setup.py").read_text(), module.__file__, "exec"), module.__dict__)
    return module


class HdFilesTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.work = Path(tmp.name)

    def steps(self, pal):
        """Every command the real prepare() runs, in order, on a stand-in source tree."""
        setup = setup_module()
        lib, version = self.work / "lib", self.work / "version"
        (lib / "source/gp2/editor").mkdir(parents=True)
        (lib / "source/gp2/examples/gped").mkdir(parents=True)
        (lib / "source/gp2/GPed").touch()
        (lib / "WOJMonitor.bin").write_bytes(b"monitor")
        disc = self.work / "disc.bin"
        disc.write_bytes(b"disc")
        ran = []

        def run(args, **kwargs):
            ran.append([str(a) for a in args])
            if "--target" in ran[-1] and "woj-native-mission" in ran[-1]:
                (version / "gp2/build").mkdir()
                for name in PROGRAMS:
                    (version / "gp2/build" / name).touch()
            return subprocess.CompletedProcess(args, 0)
        with patch.multiple(setup, LIB=lib, SOURCE=lib / "source", PAL_BIN_SHA=setup.digest(disc),
                            sound_packs=lambda *a: {}, import_pc=lambda *a: None), \
             patch.object(setup.subprocess, "run", run):
            setup.prepare(version, self.work, disc, disc if pal else None, 1)
        return version, ran

    def test_setup_makes_no_artwork_and_checks_what_it_got(self):
        version, ran = self.steps(True)
        tools = [word for command in ran for word in command if word.startswith("tools/") and word.endswith(".py")]
        self.assertEqual(tools, [])   # author-*, bundle-* and import-* are for whoever changes the artwork
        self.assertIn(["sha256sum", "-c", "tools/release-ui.sha256"], ran)
        self.assertEqual((version / "gp2/build/WOJMonitor.bin").read_bytes(), b"monitor")

    def test_first_game_alone_needs_no_sequel_artwork(self):
        self.assertFalse([c for c in self.steps(False)[1] if "tools/release-ui.sha256" in c])

    def test_package_carries_cockpits_police_mark_and_pictures(self):
        BUILD["stage_sequel_artwork"](self.work)
        cockpits = {f"assets/cockpit/{name}-completion.json" for name in ("havoc", "corsair", "raptor", "rhino")}
        for name in cockpits | {".local/ui/gp1-police-mark.bin", ".local/ui/menu-scenes-v1/18.bin"}:
            self.assertEqual((self.work / name).read_bytes(), (GP2 / name).read_bytes(), name)
        self.assertEqual({str(p.relative_to(self.work)) for p in (self.work / "assets").rglob("*.*")}, cockpits)

    def test_builder_stops_without_a_cockpit_or_with_a_wrong_picture(self):
        master = self.work / "master"
        (master / "tools").mkdir(parents=True)
        (master / ".local/ui").mkdir(parents=True)
        shutil.copytree(GP2 / "assets/cockpit", master / "assets/cockpit")
        mark = ".local/ui/gp1-police-mark.bin"
        (master / mark).write_bytes(b"wrong")
        line, = [s for s in (GP2 / "tools/release-ui.sha256").read_text().splitlines() if s.endswith(mark)]
        (master / "tools/release-ui.sha256").write_text(line + "\n")
        stage = BUILD["stage_sequel_artwork"]
        with patch.dict(stage.__globals__, GP2=master):
            with self.assertRaisesRegex(ValueError, "Artwork checksum mismatch for " + mark):
                stage(self.work / "one")
            (master / "assets/cockpit/rhino-completion.json").unlink()
            with self.assertRaisesRegex(ValueError, "Missing cockpit rhino-completion.json"):
                stage(self.work / "two")

    def test_menu_entries_have_their_own_icons(self):
        source = self.work / "usr/share/gpolice-recommissioned/source"
        for name in ("gp1/assets/icons/gpolice-recomp.png", "gp2/assets/icons/gpolice-woj.png"):
            (source / name).parent.mkdir(parents=True)
            shutil.copyfile(GP2.parent / name, source / name)
        BUILD["desktop_entries"](self.work)
        for command, icon in (("gpolice-play", "gp1/assets/icons/gpolice-recomp.png"),
                              ("gpolice-woj", "gp2/assets/icons/gpolice-woj.png")):
            lines = (self.work / f"usr/share/applications/{command}.desktop").read_text().splitlines()
            self.assertIn(f"Icon=/usr/share/gpolice-recommissioned/source/{icon}", lines)
        (source / "gp2/assets/icons/gpolice-woj.png").unlink()
        with self.assertRaisesRegex(ValueError, "Missing menu icon"):
            BUILD["desktop_entries"](self.work)

    @unittest.skipUnless((GP2 / "tools/t43/package.sh").is_file(), "the T43 kit is not in the public repository")
    def test_t43_kit_stops_without_an_hd_file(self):
        stage = self.work / "stage"
        for name in ("gp1/build32/gpolice-native", "gp2/build32/woj-native-mission", "runtime/lib/ld-linux.so.2"):
            (stage / name).parent.mkdir(parents=True, exist_ok=True)
            (stage / name).touch()
            (stage / name).chmod(0o755)
        for name in ("hud/GPoliceHUD.bin", "menus/GPoliceMenus.bin", "fonts/GPoliceMenuFonts.bin", "monitor/GPoliceMonitor.bin"):
            (stage / "gp1/assets" / name).parent.mkdir(parents=True, exist_ok=True)
            (stage / "gp1/assets" / name).write_bytes(b"x")
        done = subprocess.run(["bash", GP2 / "tools/t43/package.sh", stage, self.work / "kit"], capture_output=True, text=True)
        self.assertEqual(done.returncode, 1)
        self.assertIn("Missing HD file: gp1/assets/monitor/GPoliceMonitor.motion", done.stderr)
        self.assertFalse(list((self.work / "kit").iterdir()))


if __name__ == "__main__":
    unittest.main()
