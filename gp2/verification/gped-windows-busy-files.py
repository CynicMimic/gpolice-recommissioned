#!/usr/bin/env python3
"""GPed saves on Windows while another program holds the target open.

Antivirus, backup and search programs open a new file for a moment without
letting anyone replace it. Run with the GPed Python: no window, disc or game.
    python -X utf8 gp2/verification/gped-windows-busy-files.py EMPTY_FOLDER
"""
import ctypes as C
from ctypes import wintypes as W
from pathlib import Path
import os
import sys
import threading
import time

if os.name != "nt":
    print("SKIP: Windows only")
    raise SystemExit(77)
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "editor"))
import libraries
import project_storage as storage

kernel = C.WinDLL("kernel32", use_last_error=True)
kernel.CreateFileW.argtypes = [W.LPCWSTR, W.DWORD, W.DWORD, W.LPVOID, W.DWORD, W.DWORD, W.HANDLE]
kernel.CreateFileW.restype = W.HANDLE
kernel.CloseHandle.argtypes = [W.HANDLE]


def hold(path):
    """Open PATH for reading and refuse deletion, as such a program would."""
    handle = kernel.CreateFileW(str(path), 0x80000000, 1, None, 3, 0, None)
    assert handle != W.HANDLE(-1).value, C.get_last_error()
    return handle


def timed(action):
    start = time.monotonic()
    try:
        action()
        error = None
    except OSError as exc:
        error = exc
    return error, time.monotonic() - start


root = Path(sys.argv[1]).absolute() / "Žluťoučký kůň"
root.mkdir(parents=True)
target = root / "city.gped"
target.write_bytes(b"old")


def save(data):
    with storage.locked(root):
        storage.replace(target, data)


# A short hold: the save waits and succeeds.
handle = hold(target)
timer = threading.Timer(0.4, kernel.CloseHandle, [handle])
timer.start()
error, waited = timed(lambda: save(b"new"))
timer.join()
assert error is None and target.read_bytes() == b"new" and 0.3 < waited < 2, (error, waited)

# A hold that never ends: refused after two seconds, with the old file intact.
handle = hold(target)
error, waited = timed(lambda: save(b"lost"))
kernel.CloseHandle(handle)
assert isinstance(error, PermissionError) and target.read_bytes() == b"new" and 2 <= waited < 3.5, (error, waited)

# A read-only file is a real refusal: no waiting.
other, plain = root / "next", root / "plain"
other.write_bytes(b"x")
plain.write_bytes(b"kept")
os.chmod(plain, 0o444)
error, waited = timed(lambda: storage.move_into_place(other, plain))
assert isinstance(error, PermissionError) and plain.read_bytes() == b"kept" and waited < 1, (error, waited)
os.chmod(plain, 0o666)
other.unlink()

# A finished folder is renamed once the program reading a file inside lets go.
stage = root / "stage"
stage.mkdir()
(stage / "world.bin").write_bytes(b"world")
handle = hold(stage / "world.bin")
timer = threading.Timer(0.4, kernel.CloseHandle, [handle])
timer.start()
error, waited = timed(lambda: storage.move_into_place(stage, root / "package", False))
timer.join()
assert error is None and (root / "package/world.bin").read_bytes() == b"world", (error, waited)

# Settings use the same path.
os.environ["XDG_CONFIG_HOME"] = os.environ["APPDATA"] = os.environ["LOCALAPPDATA"] = str(root / "settings")
libraries.save({"gp1": str(root)})
settings = libraries.config_path()
assert settings.is_relative_to(root), "private settings only"
handle = hold(settings)
timer = threading.Timer(0.4, kernel.CloseHandle, [handle])
timer.start()
error, waited = timed(lambda: libraries.save({"gp1": str(root), "gp2": str(root)}))
timer.join()
assert error is None and '"gp2"' in settings.read_text(encoding="utf-8"), (error, waited)
left = [p.name for p in root.rglob("*") if p.name.endswith(".tmp") or p.name.startswith((".gped-stage", "tmp"))]
assert not left, left
print("PASS busy project, folder and settings waited for; lasting hold and read-only file refused; nothing left behind")
