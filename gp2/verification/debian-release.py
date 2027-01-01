#!/usr/bin/env python3
"""Verify the upload directory, Debian payload and optional sound ZIPs without installing on the host."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from zipfile import ZipFile


def require(condition, message):
    if not condition:
        raise ValueError(message)


def checksum(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()



def check_map_install(setup, work):
    # No media, builds or real menu changes are needed for the choice matrix.
    require(not setup.editor_enabled(None, None), "PC-only default")
    require(not setup.editor_enabled(None, False), "PC-only without editor")
    require(setup.editor_enabled(True, None), "Both games default")
    require(setup.editor_enabled(True, True), "Explicit editor with both games")
    require(not setup.editor_enabled(True, False), "Both games without map tools")
    try:
        setup.editor_enabled(None, True)
    except ValueError as exc:
        require("both games" in str(exc), "Explain the missing prerequisite")
    else:
        raise ValueError("Accepted GPed with the sequel missing")
    destination = work / "private-data/gpolice-recommissioned"
    apps = destination.parent / "applications"
    source = destination / "current/gp2/assets/icons/gped.png"
    source.parent.mkdir(parents=True)
    source.write_bytes((Path(__file__).resolve().parents[1] / "assets/icons/gped.png").read_bytes())
    icon = destination.parent / "icons/hicolor/256x256/apps/gped.png"
    apps.mkdir(parents=True, exist_ok=True)
    old = apps / "gpolice-maps.desktop"
    old.write_text("[Desktop Entry]\nX-GPolice-Setup=true\n")
    for editor in (True, False):
        setup.register_editor(destination, editor)
        require(not old.exists(), "Standalone map shortcut survived setup")
        entry = apps / "gpolice-editor.desktop"
        require(entry.is_file()==editor, "Incorrect registration for GPed")
        if editor:
            lines = entry.read_text().splitlines()
            require("Exec=gpolice-editor %f" in lines, "Incorrect editor command")
            require("Icon="+str(icon) in lines and "StartupWMClass=gped" in lines, "GPed launcher icon")
            require(icon.read_bytes()==source.read_bytes(), "GPed desktop and window icons differ")
    custom = apps / "gpolice-editor.desktop"
    custom.write_text("Existing custom shortcut")
    setup.register_editor(destination, False)
    require(custom.read_text()=="Existing custom shortcut", "User shortcut changed")


def check_installer(lib, upload, media, work, pc_iso=False):
    spec = importlib.util.spec_from_file_location("beta_setup", lib / "setup.py")
    setup = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(setup)
    check_map_install(setup, work)
    source_pc, source_pal = setup.identify(media)
    require(source_pal and bool(setup.iso_image(source_pc)) == pc_iso,
            "Expected the PAL raw image and a PC " + ("ISO" if pc_iso else "raw image"))
    inputs = work / "Folder with spaces"
    inputs.mkdir()
    pc, pal = inputs / "first disc", inputs / "second disc.Iso"
    pc.symlink_to(source_pc)
    pal.symlink_to(source_pal)
    expected = (pc, pal)
    require(setup.identify(inputs) == expected, "Renamed images with no CUE")
    for cue in media.glob("*"):
        if cue.suffix.lower() == ".cue":
            (inputs / f"sheet {len(list(inputs.iterdir()))}.CUE").symlink_to(cue)
    require(setup.identify(inputs) == expected, "Renamed CUEs referring to stale filenames")
    def rejects(reason):
        try:
            setup.identify(inputs)
        except ValueError as error:
            require(reason in str(error), str(error))
        else:
            raise ValueError(f"Missing expected error: {reason}")
    pal.unlink()
    rejects("Missing matching European")
    for cue in inputs.glob("*.CUE"):
        cue.unlink()
    require(setup.identify(inputs) == (pc, None), "PC alone")
    duplicate = inputs / "copy"
    duplicate.symlink_to(source_pc)
    rejects("exactly one supported")
    duplicate.unlink()
    with source_pal.open("rb") as stream:
        duplicate.write_bytes(stream.read(4096))
    rejects("Unrecognised raw disc")
    duplicate.unlink()
    original = work / "PC data"
    # Each ISO import extracts its own audio directory, just like a fresh setup.
    with tempfile.TemporaryDirectory(dir=work) as scratch:
        setup.import_pc(pc, Path(scratch), original)
    pc.unlink()
    iso = inputs / "archive with misleading suffix.BIN"
    subprocess.run(["genisoimage", "-quiet", "-iso-level", "3", "-o", iso, original], check=True)
    require(setup.identify(inputs) == (iso, None), "PC ISO with a BIN suffix")
    imported = work / "ISO data"
    with tempfile.TemporaryDirectory(dir=work) as scratch:
        setup.import_pc(iso, Path(scratch), imported)
    require({p.name: checksum(p) for p in original.iterdir()} ==
            {p.name: checksum(p) for p in imported.iterdir()}, "Source and rebuilt ISO imports differ")
    manifest = json.loads((lib / "sounds.json").read_text())
    for games in ((), ("gp1",), ("gp2",), ("gp1", "gp2")):
        for game, item in manifest.items():
            pack = inputs / item["file"]
            pack.unlink(missing_ok=True)
            if game in games:
                pack.symlink_to(upload / pack.name)
        with tempfile.TemporaryDirectory(dir=work) as temp:
            version = Path(temp)
            require(setup.sound_packs(inputs, version) == {g: g in games for g in manifest}, "Pack selection")
            for game, item in manifest.items():
                installed = version / game / "assets/audio"
                expected_names = set(item["members"]) if game in games else set()
                require({p.name for p in installed.glob("*")} == expected_names, "Installed audio inventory")
    bad = inputs / manifest["gp1"]["file"]
    bad.unlink()
    bad.write_bytes(b"damaged archive")
    try:
        setup.sound_packs(inputs, work)
    except ValueError as error:
        require("Incorrect SHA-256" in str(error), str(error))
    else:
        raise ValueError("Accepted damaged sound pack")
    print("PC ISO" if pc_iso else "PC raw image",
          "and PAL raw image passed renaming, stale CUE, ISO import, invalid media and sound pack checks")


def check_pc_presentation(first, master):
    """Check the packaged preparation command and the five runtime files."""
    script = (first / "scripts/prepare-dev.sh").read_text().splitlines()
    manifest = first / "presentation.sha256"
    require("bash scripts/prepare-presentation.sh" not in script, "Setup requires private PC artwork")
    check = "sha256sum --check presentation.sha256"
    if not manifest.exists() and not (first / "scripts/prepare-presentation.sh").exists():
        legacy = "848ba3967ea38e95933a623496a999d251cb44133456cc3540027d0319168b48"
        require(checksum(first / "scripts/prepare-dev.sh") == legacy, "Missing PC presentation manifest")
        return  # Original Beta 2 payload
    require(manifest.is_file() and script.count(check) == 1, "Missing PC presentation validation")
    files = ("assets/menus/GPoliceMenus.bin", "assets/monitor/GPoliceMonitor.bin",
             "assets/monitor/GPoliceMonitor.motion", "assets/fonts/GPoliceMenuFonts.bin",
             "assets/hud/GPoliceHUD.bin")
    expected = [f"{checksum(master / name)}  {name}" for name in files]
    require(manifest.read_text().splitlines() == expected, "Unexpected PC presentation manifest")
    subprocess.run(["sha256sum", "--check", "presentation.sha256"], cwd=first, check=True)


def check_runtime_files(source):
    """Check the candidate's required data and reject stray private files."""
    checkout = Path(__file__).resolve().parents[2]
    check_pc_presentation(source / "gp1", checkout / "gp1")
    second = source / "gp2"
    ui = second / "tools/release-ui.sha256"
    require(checksum(ui) == checksum(checkout / "gp2/tools/release-ui.sha256"), "Stale artwork list")
    artwork = {line.split(maxsplit=1)[1] for line in ui.read_text().splitlines()}
    require(len(artwork) == 13 and ".local/ui/gp1-police-mark.bin" in artwork, "Artwork inventory")
    cockpits = {f"{craft}-completion.json" for craft in ("havoc", "corsair", "raptor", "rhino")}
    require({p.name for p in (second / "assets/cockpit").glob("*")} == cockpits, "Missing or unexpected cockpit")
    for name in sorted(cockpits):
        name = "assets/cockpit/" + name
        require(checksum(second / name) == checksum(checkout / "gp2" / name), f"Stale {name}")
    for name in ("native/mission/surface_classes.txt", "verification/native-rhino-audio.cpp",
                 "verification/campaign/partial/story-07-rhino.pad"):
        require(checksum(second / name) == checksum(checkout / "gp2" / name), f"Stale {name}")
    for game in ("gp1", "gp2"):
        base = source / game
        track = f".local/subtitles/{game}.en.gps"
        allowed = {track}
        if game == "gp2":
            allowed.update(artwork)
        require({str(p.relative_to(base)) for p in (base / ".local").rglob("*") if p.is_file()} == allowed,
                f"Unexpected or missing {game} runtime files")
        require(checksum(base / track) == checksum(checkout / game / track), f"Stale {game} subtitle pack")
    subprocess.run(["sha256sum", "-c", ui], cwd=second, check=True)


def check_shared_files(source, checkout):
    """Verify the entire shared inventory, including files absent from the original pin."""
    tracked = subprocess.check_output(["git", "-C", checkout, "ls-files", "-z", "--", "shared"])
    expected = set(tracked.decode().split("\0")[:-1])
    staged = {str(f.relative_to(source)) for f in (source / "shared").rglob("*")
              if f.is_file() or f.is_symlink()}
    require(expected and staged == expected, "Unexpected shared source inventory")
    for name in sorted(expected):
        target = source / name
        require(not target.is_symlink() and checksum(target) == checksum(checkout / name),
                f"Missing or stale shared source: {name}")


def check_distribution_files(root, checkout):
    """Compare the extracted package against the build checkout and its pinned wheel list."""
    lib = root / "usr/share/gpolice-recommissioned"
    source = lib / "source"
    tools = checkout / "gp2/tools/beta2"
    copyright_file = root / "usr/share/doc/gpolice-recommissioned/copyright"
    names = ["NOTICES.md", *(tools / "notice-files.txt").read_text().splitlines()]
    expected = []
    for name in names:
        approved = (tools if name == "NOTICES.md" else checkout) / name
        packaged = source / name
        require(packaged.is_file() and checksum(packaged) == checksum(approved),
                f"Missing or stale installer notice: {name}")
        expected.append(approved.read_bytes())
    require(copyright_file.is_file() and copyright_file.read_bytes() == b"\n\n".join(expected),
            "Incomplete package copyright")
    pins = (tools / "wheels.sha256").read_text().splitlines()
    files = {name: sha for sha, name in (line.split() for line in pins)}
    require(len(files) == len(pins) == 5, "Unexpected build wheel pins")
    require({p.name for p in (lib / "wheels").iterdir()} == set(files), "Unexpected build wheel inventory")
    for name, sha in files.items():
        path = lib / "wheels" / name
        require(path.is_file() and checksum(path) == sha, f"Missing or stale build wheel: {name}")


def verify(upload, media=None, private_beta3=None, pc_iso=False):
    require(not pc_iso or media is not None, "Supply the complete PC ISO and PAL raw image")
    if private_beta3 is not None:
        require(re.fullmatch(r"[0-9a-f]{40}", private_beta3), "Expected a full private source commit")
    script = "install-beta-3.sh" if private_beta3 else "install-beta-2.sh"
    debian_version = "0.3.0~beta.3~pre1-1" if private_beta3 else "0.2.0~beta.2-1"
    release = "0.3.0-beta.3.pre1" if private_beta3 else "0.2.0-beta.2"
    package, = upload.glob("*.deb")
    expected = {"INSTALL.md", "SHA256SUMS", package.name, script,
                "gp1-remastered-sound.zip", "gp2-remastered-sound.zip"}
    require({p.name for p in upload.iterdir()} == expected, "Unexpected or missing release file")
    sums = (upload / "SHA256SUMS").read_text().splitlines()
    require({line.split(maxsplit=1)[1] for line in sums} == expected - {"SHA256SUMS"}, "Incomplete checksums")
    subprocess.run(["sha256sum", "-c", "SHA256SUMS"], cwd=upload, check=True)
    for key, value in (("Package", "gpolice-recommissioned"), ("Version", debian_version), ("Architecture", "all")):
        actual = subprocess.check_output(["dpkg-deb", "-f", package, key], text=True).strip()
        require(actual == value, f"Incorrect Debian {key}")
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        subprocess.run(["dpkg-deb", "-x", package, root], check=True)
        lib = root / "usr/share/gpolice-recommissioned"
        version = subprocess.check_output([sys.executable, "-B", lib / "setup.py", "--version"], text=True).strip()
        require(version == release, "Setup version")
        require(package.name == f"gpolice-recommissioned_{version}-1_all.deb", "Release filename")
        require(package.name in (upload / script).read_text(), "Script package selection")
        marker = lib / "private-beta3.commit"
        if private_beta3:
            require(marker.read_text() == private_beta3 + "\n", "Private source commit mismatch")
            guide = (upload / "INSTALL.md").read_text()
            require(release in guide and script in guide and "Do not distribute" in guide,
                    "Private installation instructions")
            require(guide == (root / "usr/share/doc/gpolice-recommissioned/README.md").read_text(),
                    "Mismatched private installer instructions")
            require((lib / "source/shared").is_dir(), "Missing shared sources")
        else:
            require(not marker.exists(), "Unexpected private source marker")
        source = lib / "source"
        second = source / "gp2"
        expected_icon = Path(__file__).resolve().parents[1] / "assets/icons/gped.png"
        require(checksum(second/"assets/icons/gped.png")==checksum(expected_icon), "Stale GPed icon in package")
        require(not (root/"usr/bin/gpolice-maps").exists(), "Retired map launcher")
        require(not (root/"usr/share/applications/gpolice-maps.desktop").exists(), "Retired shortcut")
        for name in ("gpolice-play", "gpolice-woj"):
            entry = (root/"usr/share/applications"/(name+".desktop")).read_text().splitlines()
            icon, = [line[6:] for line in entry if line.startswith("Icon=/")] or [""]
            require(icon and (root/icon.lstrip("/")).is_file(), f"{name} has no icon of its own in the package")
        for name in ("gpolice-editor",):
            require((root/"usr/bin"/name).is_file(), f"Missing {name}")
            require(not (root/"usr/share/applications"/(name+".desktop")).exists(),
                    "Map shortcuts must follow per-user setup")
        for name in ("native/mission/gped_preview.cpp", "native/mission/gped_preview.cmake",
                     "editor/graphics.py", "editor/graphics_ui.py", "editor/preview_graphics.py", "editor/custom_maps.py", "editor/custom_browser.py", "editor/custom_ui.py",
                     "editor/catalogue.py", "examples/gped/relay-shift.gped", "examples/gped/outer-beacon.gped"):
            require((second/name).is_file(), f"Missing map component {name}")
        entries = [p for p in root.rglob("*") if p.is_file()]
        for p in entries:
            require(not (set(p.parts) & {".git", "__pycache__", "play-saves", "play-runs", "oem-disc", "data-view-v2"}), str(p))
            require(p.suffix.lower() not in {".iso", ".cue", ".exe", ".rdt", ".rdi", ".mpg", ".gpn", ".sav", ".wojsave"}, str(p))
            require(p.name not in ("woj-native-mission", "gpolice-native") and not p.name.startswith("recomp_00"), str(p))
        check_runtime_files(source)
        require(checksum(lib / "WOJMonitor.bin") == checksum(Path(__file__).resolve().parents[1] / "build/WOJMonitor.bin"),
                "Missing or stale monitor pack")
        check_shared_files(source, Path(__file__).resolve().parents[2])
        check_distribution_files(root, Path(__file__).resolve().parents[2])
        require(not (source / "gp1/assets/audio").exists(), "GP1 sound in main package")
        require(json.loads((second / "assets/audio/index.json").read_bytes())["archives"] == {}, "Default sound selection")
        require(not list((second / "assets/audio").glob("*.zip")), "GP2 sound in main package")
        sounds = json.loads((lib / "sounds.json").read_text())
        require(set(sounds) == {"gp1", "gp2"}, "Both optional ZIPs must be declared")
        for game, item in sounds.items():
            require(item["file"] == f"{game}-remastered-sound.zip", f"{game} sound filename")
            archive = upload / item["file"]
            require(checksum(archive) == item["sha256"], f"{game} installer sound checksum")
            with ZipFile(archive) as z:
                require(sorted(z.namelist()) == sorted(item["members"]), f"{game} sound inventory")
                require(z.testzip() is None, f"{game} sound CRC")
        if media:
            check_installer(lib, upload, media, root, pc_iso)
        print(f"{len(entries)} Debian payload files, 13 artwork hashes, four cockpits, both optional sound archives and upload inventory passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("upload", type=Path)
    parser.add_argument("--private-beta3", metavar="COMMIT", help="verify the private Beta 3 rehearsal and exact source pin")
    discs = parser.add_mutually_exclusive_group()
    discs.add_argument("--media", type=Path, help="exercise setup with the two original raw discs and their CUE sheets")
    discs.add_argument("--iso-media", type=Path, help="test the complete PC ISO with audio and the raw PAL image and CUE")
    args = parser.parse_args()
    media = args.media or args.iso_media
    verify(args.upload.resolve(), media.resolve() if media else None, args.private_beta3, bool(args.iso_media))
