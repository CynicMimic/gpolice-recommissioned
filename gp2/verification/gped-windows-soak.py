#!/usr/bin/env python3
"""Long GPed session on Windows: many maps, edits, saves and F5 runs in one editor.

Takes the environment of gped-windows-e3.py (private profile, both players, the
preview DLL). SCRATCH must not exist. The parts can run on their own:
    python -I -B -X utf8 gp2/verification/gped-windows-soak.py QT DEPS SCRATCH [maps] [reopen] [stops] [saves]
Memory, handles and window objects of the editor are recorded after every step.
"""
import argparse
import ctypes as C
from ctypes import wintypes as W
import json
import os
from pathlib import Path
import sys
import time

parser = argparse.ArgumentParser()
parser.add_argument("qt", type=Path)
parser.add_argument("deps", type=Path)
parser.add_argument("scratch", type=Path)
parser.add_argument("parts", nargs="*", default=[])
parser.add_argument("--cycles", type=int, default=12, help="F5 runs in the stops part")
parser.add_argument("--rounds", type=int, default=6, help="rounds over every map in the reopen part")
parser.add_argument("--saves", type=int, default=300)
args = parser.parse_args()
parts = args.parts or ["maps", "reopen", "stops", "saves"]
root = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(args.qt.resolve()), str(args.deps.resolve()), str(root / "editor")]
from PySide6.QtCore import QCoreApplication, QEvent, Qt
from PySide6.QtWidgets import QApplication
from shiboken6 import delete
from portable import Folder
from project import load
from qt_studio import Studio, resolve

app = QApplication(["GPed soak"])
app.setApplicationName("GPed")
folder = args.scratch.resolve()
folder.mkdir(parents=True)
samples = sorted((root / "examples/gped").glob("*.gped"))
kernel = C.WinDLL("kernel32", use_last_error=True)
user = C.WinDLL("user32", use_last_error=True)
psapi = C.WinDLL("psapi")


class Memory(C.Structure):
    _fields_ = [("cb", W.DWORD), ("faults", W.DWORD)] + [
        (name, C.c_size_t) for name in ("peak", "working", "a", "b", "c", "d", "pagefile", "e", "private")]


class Entry(C.Structure):
    _fields_ = [("size", W.DWORD), ("usage", W.DWORD), ("pid", W.DWORD), ("heap", C.c_size_t), ("module", W.DWORD),
                ("threads", W.DWORD), ("parent", W.DWORD), ("priority", W.LONG), ("flags", W.DWORD), ("name", W.WCHAR * 260)]


kernel.GetCurrentProcess.restype = W.HANDLE
kernel.CreateToolhelp32Snapshot.restype = W.HANDLE
kernel.Process32FirstW.argtypes = kernel.Process32NextW.argtypes = [W.HANDLE, C.POINTER(Entry)]
kernel.CloseHandle.argtypes = [W.HANDLE]
kernel.GetProcessHandleCount.argtypes = [W.HANDLE, C.POINTER(W.DWORD)]
psapi.GetProcessMemoryInfo.argtypes = [W.HANDLE, C.POINTER(Memory), W.DWORD]
user.GetGuiResources.argtypes = [W.HANDLE, W.DWORD]
enum = C.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
user.EnumWindows.argtypes = [enum, W.LPARAM]
user.GetWindowThreadProcessId.argtypes = [W.HWND, C.POINTER(W.DWORD)]
user.PostMessageW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]
user.GetWindow.argtypes = [W.HWND, W.UINT]
user.GetWindow.restype = W.HWND


def usage():
    me, memory, handles = kernel.GetCurrentProcess(), Memory(), W.DWORD()
    memory.cb = C.sizeof(memory)
    psapi.GetProcessMemoryInfo(me, C.byref(memory), memory.cb)
    kernel.GetProcessHandleCount(me, C.byref(handles))
    return [round(memory.private / 2**20, 1), handles.value, user.GetGuiResources(me, 0) + user.GetGuiResources(me, 1)]


def processes():
    snapshot, entry, rows = kernel.CreateToolhelp32Snapshot(2, 0), Entry(), []
    entry.size = C.sizeof(entry)
    more = kernel.Process32FirstW(snapshot, C.byref(entry))
    while more:
        rows.append((entry.pid, entry.parent, entry.name.lower()))
        more = kernel.Process32NextW(snapshot, C.byref(entry))
    kernel.CloseHandle(snapshot)
    return rows


def descendants(owner):
    rows, found, todo = processes(), {}, {owner}
    while todo:
        children = {pid: name for pid, parent, name in rows if parent in todo and pid not in found}
        found.update(children)
        todo = set(children)
    return found


def player_window(owner):
    game = {pid for pid, name in descendants(owner).items() if name.startswith(("gpolice-native", "woj-native", "gped-player"))}
    found = []

    @enum
    def visit(hwnd, _):
        pid = W.DWORD()
        user.GetWindowThreadProcessId(hwnd, C.byref(pid))
        if pid.value in game and not user.GetWindow(hwnd, 4):
            found.append((hwnd, pid.value))
        return True
    user.EnumWindows(visit, 0)
    return found[0] if found else None


issues = []


def events():
    """Serve the editor. Outside exec(), Qt keeps deleteLater() objects until they are asked for."""
    app.processEvents()
    QCoreApplication.sendPostedEvents(None, QEvent.Type.DeferredDelete)


def until(done, seconds, what):
    end = time.monotonic() + seconds
    while not done():
        events()
        if issues:
            raise RuntimeError(f"{what} · {issues[-1]}")
        assert time.monotonic() < end, f"Timed out: {what}"
        time.sleep(.02)


def rest(seconds):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        events()
        time.sleep(.02)


def project(sample, number):
    made = Folder.create(folder / f"{number:02} Mapa-Ž {sample.stem}", sample.stem, load(sample), f"{sample.stem}.gped")
    return made.root / "project.gpedproject"


first = project(samples[0], 0)
studio = Studio(*resolve(None, first))
studio.setAttribute(Qt.WidgetAttribute.WA_DontShowOnScreen)
studio.resize(1152, 768)
studio.show()
studio.error = lambda message: issues.append(str(message))
events()
record = {"start": usage(), "steps": []}


# The old software OpenGL needs these for the 3D view, and G-Police refuses to start with them.
OVERRIDES = {name: os.environ[name] for name in ("MESA_GL_VERSION_OVERRIDE", "MESA_GLSL_VERSION_OVERRIDE") if name in os.environ}


def play(name, how, seconds=4):
    for variable in OVERRIDES:
        del os.environ[variable]
    try:
        return play_game(name, how, seconds)
    finally:
        os.environ.update(OVERRIDES)


def play_game(name, how, seconds):
    """F5, wait for the state to interrupt, end the run in the given way and check nothing is left."""
    started = time.monotonic()
    studio.play_action.trigger()
    until(lambda: studio.process is not None and studio.process.processId() != 0, 20, f"{name} F5 starts")
    owner, run = studio.process.processId(), studio.run_dir
    owned = {}
    if how == "at once":
        rest(.3)
        owned = descendants(owner)
        studio.stop()
    else:
        def ready():
            assert studio.process is not None, f"{name} ended before its window: {studio.logfile.read_text(errors='replace')[-600:]}"
            return player_window(owner) is not None
        until(ready, 150, f"{name} game window")
        rest(seconds)
        if studio.k.game == "gp2" and seconds > 2:
            until(lambda: studio.process is None or studio.debug.data.get("objectives") is not None, 60, f"{name} live mission state")
        assert studio.process is not None, f"{name} stopped by itself: {studio.logfile.read_text(errors='replace')[-600:]}"
        owned = descendants(owner)
        if how == "close":
            # The player replaces its loading window, so ask again.
            until(lambda: (found := player_window(owner)) and user.PostMessageW(found[0], 0x0010, 0, 0), 20, f"{name} close message")
        else:
            studio.stop()
    until(lambda: studio.process is None, 20, f"{name} returns to the editor")
    assert not run.exists() and not studio.running, f"{name} left its run folder"
    alive = {pid for pid, _, _ in processes()}
    assert not alive & {owner, *owned}, f"{name} left a process"
    return round(time.monotonic() - started, 1)


def note(step, **more):
    record["steps"].append({"step": step, "usage": usage(), **more})
    print(step, *more.values(), record["steps"][-1]["usage"], flush=True)
    (folder / "soak.json").write_text(json.dumps(record, indent=1), encoding="utf-8")


def edit(number):
    key = next(iter(studio.p["objects"]), None)

    def apply(p):
        p["title"] = f"Soak {number}"
        if key:
            p["objects"][key]["x"] += 64 if number % 2 else -64
    studio.change(apply)


if "maps" in parts:
    for number, sample in enumerate(samples, 1):
        manifest = project(sample, number)
        assert studio.open_path(manifest), issues
        events()
        edit(number)
        changed = studio.p["title"]
        studio.undo(False)
        assert studio.p["title"] != changed
        studio.undo(True)
        assert studio.save_map() and resolve(None, manifest)[0]["title"] == changed
        frame = studio.perspective.grabFramebuffer()
        colours = len(set(bytes(frame.constBits())))
        assert studio.perspective.isValid() and not studio.perspective.failure and colours > 16, (sample.stem, studio.perspective.failure, colours)
        note(f"map {sample.stem}", f5=play(sample.stem, "close" if number % 2 else "stop"), colours=colours)

if "reopen" in parts:
    # The first round loads each city's library. Later rounds must not add to it.
    manifests = [project(sample, 60 + number) for number, sample in enumerate(samples)]
    rounds = []
    for number in range(args.rounds):
        for manifest in manifests:
            assert studio.open_path(manifest), issues
            events()
            studio.perspective.grabFramebuffer()
        note(f"round {number + 1}")
        rounds.append(record["steps"][-1]["usage"])
    grown = rounds[-1][0] - rounds[1][0]
    print(f"{grown / (len(rounds) - 2) / len(samples):.2f} MB for each map reopened")

if "stops" in parts:
    assert studio.open_path(project(root / "examples/gped/relay-shift.gped", 40)), issues
    for number in range(args.cycles):
        how = ("at once", "close", "stop")[number % 3]
        note(f"cycle {number + 1} {how}", f5=play(f"cycle {number + 1}", how, 1))

if "saves" in parts:
    manifest = project(root / "examples/gped/relay-gp2.gped", 50)
    assert studio.open_path(manifest), issues
    slowest = 0
    for number in range(args.saves):
        edit(number)
        began = time.monotonic()
        assert studio.save_map(), issues
        slowest = max(slowest, time.monotonic() - began)
        events()
        if number % 50 == 49:
            note(f"saves {number + 1}", slowest_ms=round(slowest * 1000))
    assert resolve(None, manifest)[0]["title"] == f"Soak {args.saves - 1}"
    left = [p.name for p in manifest.parent.rglob("*") if p.name.startswith((".gped-stage", ".gped-pending", "tmp")) or p.suffix == ".tmp"]
    assert not left, left

assert not issues, issues
assert studio.close()
delete(studio)
events()
record["end"] = usage()
(folder / "soak.json").write_text(json.dumps(record, indent=1), encoding="utf-8")
print("PASS", parts, "start", record["start"], "end", record["end"])
