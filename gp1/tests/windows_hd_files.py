"""windows_hd_files.py PROGRAM GP1: the built Windows game finds its HD HUD, menus and lettering.

It runs the real program on a missing game image. The program reads its HD files
before it opens that image, so the log shows whether each was found, without a
disc, a window or sound."""
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile

program, gp1 = (Path(a).resolve() for a in sys.argv[1:3])
FILES = ("hud/GPoliceHUD.bin", "menus/GPoliceMenus.bin", "fonts/GPoliceMenuFonts.bin",
         "monitor/GPoliceMonitor.bin", "monitor/GPoliceMonitor.motion", "icons/gpolice-recomp.bmp")


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").digest()


for name in FILES:
    staged = program.parent / "assets" / name
    assert staged.is_file(), f"not beside the program: assets/{name}"
    assert digest(staged) == digest(gp1 / "assets" / name), f"out of date: assets/{name}"
with tempfile.TemporaryDirectory() as scratch:
    scratch = Path(scratch)
    ini = scratch / "GPoliceNative.ini"
    ini.write_bytes((gp1 / "config/GPoliceNative.ini").read_bytes())
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("GP_", "HLE_", "RECOMP_", "SDL_"))}
    env.update(SDL_AUDIODRIVER="dummy", USERPROFILE=str(scratch), LOCALAPPDATA=str(scratch), APPDATA=str(scratch))
    run = subprocess.run([program, scratch / "absent.gpn", scratch, scratch, ini], cwd=scratch, env=env,
                         capture_output=True, timeout=45)
    log = (run.stdout + run.stderr).decode("utf-8", "replace")
assert "[presentation]" not in log and "pack missing" not in log, log[-3000:]
assert "[hud-phosphor] Loaded" in log and "[menu-fonts] Loaded" in log, log[-3000:]
print(f"PASS {len(FILES)} HD files beside the program; HUD and menu lettering loaded")
