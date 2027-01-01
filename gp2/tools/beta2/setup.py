#!/usr/bin/python3
"""Prepare the games from adjacent original discs and optional sound packs."""
import argparse
import errno
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import wave
from zipfile import ZipFile

LIB = Path(__file__).resolve().parent
SOURCE = LIB / "source"
sys.path[:0] = [str(SOURCE / "gp1/scripts"), str(SOURCE / "gp2"), str(LIB)]
from stream_hash import sha256_stream
from disc_source import copy_audio
from import_disc import BIN_SHA, EXE_SHA, FILES, TRACKS, import_bin
from pal_disc import data_track

PRIVATE_PIN = LIB / "private-beta3.commit"
SOURCE_COMMIT = None  # Stamped only by the private packaging mode.
if SOURCE_COMMIT is None and PRIVATE_PIN.exists():
    raise ValueError("Unexpected private source marker in Beta 2")
if SOURCE_COMMIT is not None and (not re.fullmatch(r"[0-9a-f]{40}", SOURCE_COMMIT)
                                  or not PRIVATE_PIN.is_file()
                                  or PRIVATE_PIN.read_bytes() != (SOURCE_COMMIT + "\n").encode()):
    raise ValueError("Invalid private Beta 3 source marker")
RELEASE, BETA = ("0.3.0-beta.3.pre1", 3) if SOURCE_COMMIT else ("0.2.0-beta.2", 2)
PAL_BIN_SHA = "d8ab752890a3f186a97f42758632c072606b6f63703c2c5a4e9ac70938d9b20d"


def digest(path):
    with path.open("rb") as stream:
        return sha256_stream(stream)


def iso_names(iso):
    listed = subprocess.check_output(["isoinfo", "-i", iso, "-f"], text=True)
    return {s[1:].split(";")[0].upper(): s for s in listed.splitlines() if s.startswith("/") and s.count("/") == 1}


def iso_file(iso, record, dest):
    with dest.open("wb") as out:
        subprocess.run(["isoinfo", "-i", iso, "-x", record], stdout=out, check=True)


def iso_image(path):
    with path.open("rb") as stream:
        stream.seek(16 * 2048 + 1)
        return stream.read(6) == b"CD001\x01"


def identify(folder):
    pc, pal, cues = [], [], []
    for path in sorted(folder.iterdir()):
        if not path.is_file():
            continue
        with path.open("rb") as stream:
            raw = stream.read(12) == b"\x00" + b"\xff" * 10 + b"\x00"
        if raw:
            checksum = digest(path)
            if checksum == BIN_SHA:
                pc.append(path)
            elif checksum == PAL_BIN_SHA:
                pal.append(path)
            else:
                raise ValueError(f"Unrecognised raw disc {path.name}. Check the edition and that the image is complete.")
        elif iso_image(path):
            names = iso_names(path)
            if "GPOLICE.EXE" in names:
                exe = subprocess.check_output(["isoinfo", "-i", path, "-x", names["GPOLICE.EXE"]])
                if hashlib.sha256(exe).hexdigest() == EXE_SHA:
                    pc.append(path)
        elif path.suffix.lower() == ".cue":
            cues.append(path)

    # Raw images contain the complete supported layouts. A leftover CUE may
    # signal a missing disc, but its FILE line need not match a local filename.
    if len(pc) == 1 and len(pal) == 1:
        return pc[0], pal[0]
    for cue in cues:
        if cue.stat().st_size > 1024 * 1024:
            raise ValueError(f"Invalid CUE sheet: {cue.name}")
        try:
            data_track(cue)
        except ValueError:
            if not any(line.strip().upper().startswith("TRACK ") and line.strip().upper().endswith(" AUDIO")
                       for line in cue.read_text(encoding="utf-8-sig", errors="replace").splitlines()):
                raise ValueError(f"Unsupported CUE layout in {cue.name}. Supply the complete single raw image.")
            if not pc:
                raise ValueError(f"Missing matching PC image for {cue.name}.")
        else:
            if not pal:
                raise ValueError(f"Missing matching European Weapons of Justice image for {cue.name}.")
    if len(pc) != 1 or len(pal) > 1:
        raise ValueError("Place exactly one supported G-Police PC OEM v1.19.2 image here. Add one European PAL SCES-01625 raw image for the sequel.")
    return pc[0], pal[0] if pal else None


def import_pc(pc, scratch, dest):
    dest.mkdir(parents=True)
    if not iso_image(pc):
        import_bin(pc, scratch, dest)
        return
    names = iso_names(pc)
    for name in FILES:
        if name not in names:
            raise ValueError(f"Supported PC ISO is missing {name}")
        iso_file(pc, names[name], dest / name)
    if digest(dest / "GPOLICE.EXE") != EXE_SHA:
        raise ValueError("Unsupported PC executable")
    tracks = {n + ".DA" for n, _, _ in TRACKS}
    if tracks <= names.keys():
        audio = scratch / "audio"
        audio.mkdir()
        for name in tracks:
            iso_file(pc, names[name], audio / name)
        copy_audio(audio, dest)
    else:
        copy_audio(pc.parent, dest)


def sound_packs(folder, version):
    result = {}
    for game, info in json.loads((LIB / "sounds.json").read_text()).items():
        path = folder / info["file"]
        result[game] = path.is_file()
        if not result[game]:
            print(f"{game}: optional sound ZIP absent, using original disc audio.", flush=True)
            continue
        if digest(path) != info["sha256"]:
            raise ValueError(f"Incorrect SHA-256 for {path.name}. Replace it or move it out of the installer folder.")
        target = version / game / "assets/audio"
        target.mkdir(parents=True, exist_ok=True)
        with ZipFile(path) as z:
            if sorted(z.namelist()) != sorted(info["members"]):
                raise ValueError(f"Unexpected files in {path.name}")
            for name in info["members"]:
                with z.open(name) as src, (target / name).open("wb") as dest:
                    shutil.copyfileobj(src, dest)
        print(f"{game}: installed {path.name}", flush=True)
    return result


def editor_enabled(pal, choice):
    if choice and not pal:
        raise ValueError("GPed requires both games. Include the Weapons of Justice disc or omit --editor.")
    return bool(pal) and choice is not False


def install_editor_icon(root):
    """Give the desktop the same PNG as the active GTK editor."""
    source = root / "current/gp2/assets/icons/gped.png"
    if not source.is_file():
        return "applications-games"
    target = root.parent / "icons/hicolor/256x256/apps/gped.png"
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=target.parent) as staging:
        staged = Path(staging) / target.name
        shutil.copyfile(source, staged)
        staged.replace(target)
    return target


def register_editor(root, editor):
    """Retire only the old setup-owned map shortcut. Preserve user entries."""
    apps = root.parent / "applications"
    apps.mkdir(parents=True, exist_ok=True)
    marker = "X-GPolice-Setup=true"
    for command in ("gpolice-maps", "gpolice-editor"):
        path = apps / (command + ".desktop")
        if path.exists() and marker not in path.read_text(errors="replace").splitlines():
            print(f"Keeping existing {path.name}.")
            continue
        if command == "gpolice-maps" or not editor:
            path.unlink(missing_ok=True)
            continue
        icon = str(install_editor_icon(root)).replace("\\", "\\\\")
        with tempfile.TemporaryDirectory(dir=apps) as staging:
            entry = Path(staging) / path.name
            entry.write_text(f"[Desktop Entry]\nType=Application\nName=GPed\nExec=gpolice-editor %f\n"
                             f"Icon={icon}\nStartupWMClass=gped\nCategories=Game;\nTerminal=false\n{marker}\n")
            entry.replace(path)


def installation_metadata(pal, editor, sounds):
    metadata = dict(version=RELEASE, beta=BETA, gp1=True, gp2=bool(pal), editor=editor, sounds=sounds)
    if SOURCE_COMMIT:
        metadata.update(private=True, source_commit=SOURCE_COMMIT)
    return metadata


def prepare(version, folder, pc, pal, jobs, editor=None):
    editor = editor_enabled(pal, editor)
    gp1, gp2 = version / "gp1", version / "gp2"
    shutil.copytree(SOURCE, version, dirs_exist_ok=True, symlinks=True)
    sounds = sound_packs(folder, version)
    with tempfile.TemporaryDirectory(dir=version) as scratch:
        import_pc(pc, Path(scratch), gp1 / "local/oem-disc")
    def run(cwd, *args):
        subprocess.run(args, cwd=cwd, check=True)
    run(gp1, sys.executable, "-m", "venv", ".venv")
    run(gp1, ".venv/bin/python", "-m", "pip", "install", "--no-index", "--find-links", LIB / "wheels", "-r", "requirements.txt")
    run(gp1, "bash", "scripts/prepare-dev.sh")
    def compile_game(root, target):
        run(root, "cmake", "-S", ".", "-B", "build", "-DCMAKE_BUILD_TYPE=Release")
        run(root, "cmake", "--build", "build", "--target", target, "--parallel", str(jobs))
    compile_game(gp1, "gpolice-native")
    if pal:
        media = version / "media"
        media.mkdir()
        binary = media / "Weapons of Justice.bin"
        shutil.copyfile(pal, binary)
        if digest(binary) != PAL_BIN_SHA:
            raise ValueError("The sequel requires the complete English PAL SCES-01625 track")
        cue = media / "Weapons of Justice.cue"
        cue.write_text('FILE "Weapons of Justice.bin" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00\n')
        # The package carries all artwork finished, cockpits included.
        run(gp2, "sha256sum", "-c", "tools/release-ui.sha256")
        compile_game(gp2, "woj-native-mission")
        for name in ("woj-native-mission", "gped-player", "gped-routes", "libgped-preview.so"):
            if not (gp2 / "build" / name).is_file():
                raise ValueError(f"Incomplete native editor installation. Missing {name}")
        shutil.copy2(LIB / "WOJMonitor.bin", gp2 / "build/WOJMonitor.bin")
    (version / "installed.json").write_text(json.dumps(installation_metadata(pal, editor, sounds)))
    env = dict(os.environ, GPED_NO_SETTINGS="1", GPED_GP1_ROOT=str(gp1),
               GPED_GP1_DATA=str(gp1/"local/oem-disc"), WOJ_CUE=str(version/"media/Weapons of Justice.cue"),
               GPED_PLAYER=str(gp2/"build/gped-player"),
               WOJ_NATIVE_BINARY=str(gp2/"build/woj-native-mission"))
    if pal:
        subprocess.run([sys.executable, "GPed", "--check-install"], cwd=gp2, env=env, check=True)
    # Prepare the persistent campaign slots before publishing this generation.
    games = ["gp1", "gp2"] if pal else ["gp1"]
    subprocess.run([sys.executable, "GPed", "--prepare-campaigns", *games], cwd=gp2, env=env, check=True)
    if not editor:
        (gp2 / "GPed").unlink()
        shutil.rmtree(gp2 / "editor")
        shutil.rmtree(gp2 / "examples/gped")


def preserve_settings(root, version, pal):
    """Keep pre-upgrade INIs with this generation, independent of subsequent edits."""
    if not (root / "current/installed.json").is_file():
        return
    paths = {"GPoliceNative.ini": root / "GPoliceNative.ini"}
    if pal:
        # Match the sequel's environment and default paths. A per-launch
        # --config override is only known to the player at launch time.
        config = Path(os.environ.get("XDG_CONFIG_HOME", ""))
        if not config.is_absolute():
            config = Path.home() / ".config"
        paths["GPoliceWOJ.ini"] = Path(os.environ.get("WOJ_CONFIG") or config / "gpolice-woj/GPoliceWOJ.ini")
    previous = version / "previous-settings"
    for name, path in paths.items():
        if path.is_file():
            previous.mkdir(mode=0o700, exist_ok=True)
            shutil.copyfile(path, previous / name)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--version", action="version", version=RELEASE)
    ap.add_argument("folder", nargs="?", type=Path, default=Path.cwd())
    ap.add_argument("--jobs", type=int, default=2)
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--editor", dest="editor", action="store_true", help="require both games and install GPed")
    mode.add_argument("--without-editor", dest="editor", action="store_false", help="omit GPed and custom map play")
    ap.set_defaults(editor=None)
    args = ap.parse_args()
    if os.geteuid() == 0:
        ap.error("Run setup as your normal desktop user.")
    if args.jobs < 1:
        ap.error("--jobs must be at least one")
    if subprocess.check_output(["dpkg", "--print-architecture"], text=True).strip() not in ("i386", "amd64"):
        ap.error(f"Beta {BETA} requires x86 Linux (amd64 or i386).")
    folder = args.folder.resolve(strict=True)
    pc, pal = identify(folder)
    editor = editor_enabled(pal, args.editor)
    root = (Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local/share") / "gpolice-recommissioned").resolve()
    root.mkdir(mode=0o700, parents=True, exist_ok=True)
    with (root / "install.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        version = Path(tempfile.mkdtemp(prefix=f"beta{BETA}-", dir=root))
        try:
            print(f"Building in {version}. Both games keep your settings and saves between installations.", flush=True)
            prepare(version, folder, pc, pal, args.jobs, editor)
            preserve_settings(root, version, pal)
            (root / "saves").mkdir(exist_ok=True)
            with tempfile.TemporaryDirectory(dir=root) as temp:
                ini = root / "GPoliceNative.ini"
                if not ini.is_file():
                    # A short copy must never become the persistent settings.
                    # Link a complete file without replacing a concurrent edit.
                    staged = Path(temp) / ini.name
                    shutil.copyfile(version / "gp1/config/GPoliceNative.ini", staged)
                    try:
                        os.link(staged, ini)
                    except FileExistsError:
                        if not ini.is_file():
                            raise ValueError(f"Settings path is not a regular file: {ini}") from None
                    except OSError as exc:
                        if exc.errno in (errno.EPERM, errno.ENOSYS, errno.EOPNOTSUPP, errno.EMLINK):
                            raise ValueError(f"Cannot create settings safely at {ini}. "
                                             "Use a writable location that allows hard links.") from exc
                        raise
                link = Path(temp) / "current"
                link.symlink_to(version.name)
                link.replace(root / "current")
        except BaseException:
            if (root / "current").resolve() != version:
                shutil.rmtree(version)
            raise
        if (version / "previous-settings").is_dir():
            print(f"Previous settings saved in {version.name}/previous-settings.")
        # The new generation is already active. A desktop failure does not
        # undo that switch and must not tell the player that setup failed.
        try:
            register_editor(root, editor)
        except OSError as exc:
            print(f"Games installed in {version.name}. Could not update the GPed desktop shortcut ({exc}).",
                  file=sys.stderr)
    print("Installed G-Police." + (" Weapons of Justice is ready." if pal else
          " Add the sequel disc and rerun setup to install both games.") + (" GPed is ready." if editor else ""))


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, subprocess.SubprocessError, wave.Error) as exc:
        sys.exit(f"Setup failed: {exc}")
