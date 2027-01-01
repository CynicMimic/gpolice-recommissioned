#!/usr/bin/env python3
"""Assemble the Debian source installer from the reviewed public export and approved runtime artwork."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile
from zipfile import ZipFile, ZIP_STORED, ZIP_DEFLATED

HERE = Path(__file__).resolve().parent
GP2 = HERE.parents[1]
GP1 = GP2.parent / "gp1"
SHARED = GP2.parent / "shared"
PUBLIC = "7e4b016ae1d584af90a57e71b8d98b9707380bde"
PACKAGE = "gpolice-recommissioned_0.2.0-beta.2-1_all.deb"


def digest(path):
    with path.open("rb") as src:
        return hashlib.file_digest(src, "sha256").hexdigest()


def copy(source, dest):
    dest.parent.mkdir(parents=True, exist_ok=True)
    if source.is_dir():
        shutil.copytree(source, dest, dirs_exist_ok=True, ignore=shutil.ignore_patterns("__pycache__", "*.pyc"))
    else:
        shutil.copy2(source, dest)


def export(repo, dest, temp, revision=None):
    """Extract the package sources from the selected commit and report whether it has shared/."""
    # Since 17 December 2026 both games take their common code, SMAA included,
    # from the top-level shared/ folder, and G-Police builds from gp1/ and
    # shared/ alone. The pinned Beta 2 commit predates it: there SMAA is in each
    # game's third_party/ and the settings faces are in gp2/native/common.
    revision = PUBLIC if revision is None else revision
    shared = subprocess.run(["git", "-C", repo, "cat-file", "-e", f"{revision}:shared"],
                            stderr=subprocess.DEVNULL).returncode == 0
    paths = ["gp1/" + name for name in ("CMakeLists.txt", "cmake", "disc-tables.sha256", "requirements.txt", "config",
             "scripts", "src", "tests", "evidence", "assets/cockpit")]
    paths += ["gp2/" + name for name in ("CMakeLists.txt", "cmake", "host", "native", "verification",
              "play", "GPed", "pal_disc.py", "editor", "examples", "tools", "config")]
    if shared:
        paths += ["shared", "LICENSE.md", "CREDITS.md"]
        # Older public exports may also carry the original PC notice bundle.
        for name in ("gp1/notices", "gp1/NOTICES.md"):
            if not subprocess.run(["git", "-C", repo, "cat-file", "-e", f"{revision}:{name}"],
                                  stderr=subprocess.DEVNULL).returncode:
                paths.append(name)
    else:
        paths += ["gp1/notices", "gp1/NOTICES.md", "gp1/third_party/smaa", "gp2/third_party"]
    subprocess.run(["git", "-C", repo, "archive", "-o", temp, revision, *paths], check=True)
    with tarfile.open(temp) as tar:
        tar.extractall(dest, filter="data")
    return shared


def stage_shared(tree):
    """Copy only versioned shared files, even for a historical export without shared/."""
    root = GP2.parent
    tracked = subprocess.check_output(["git", "-C", root, "ls-files", "-z", "--", "shared"])
    if not tracked:
        raise ValueError("No tracked shared sources found")
    for name in tracked.decode().split("\0")[:-1]:
        if (root / name).is_symlink() or not (root / name).is_file():
            raise ValueError(f"Expected a regular shared file: {name}")
        copy(root / name, tree / name)


def overlay_custom_maps(second):
    # The archived Beta 2 tree predates the combined map format. Stage the
    # matched editor, player and native display dependencies before applying
    # the existing Python 3.10 compatibility patch. Never package local caches.
    copy(GP1 / "scripts/play_native.py", second.parent / "gp1/scripts/play_native.py")
    for name in ("GPed", "play", "editor/style.css", "tools/install-app-shortcut.py",
                 "verification/gped-model-view.py", "verification/gped-qt.py", "verification/gped-map-library.py", "verification/gped-graphics.py", "config/GPoliceWOJ.ini", "examples/gped/relay-shift.gped", "examples/gped/blackout-run.gped",
                 "examples/gped/motorway-workshop.gped", "examples/gped/outer-beacon.gped", "verification/gped-custom-maps.py",
                 "verification/gped-blocks.py", "verification/gped-block-catalogue.py", "verification/gped-block-transfer.py",
                 "verification/gped-block-render.py", "verification/gped-block-parts.py",
                 "verification/gped-block-qt.py", "verification/gped-motorway.cpp", "verification/gped-block-cities.py",
                 "verification/evidence/gped-block-transfer-20261214.tsv",
                 "docs/GPED-BLOCKS.md", "docs/GPED-STILLS.md", "docs/GPED-RENDERER-6A.md",
                 "docs/GPED-P1.md", "docs/GPED.md", "docs/GPED-IMPLEMENTATION.md", "docs/GPED-COMMANDS.md"):
        copy(GP2 / name, second / name)
    demo = GP2 / "examples/projects/Night Shift"
    for path in demo.rglob("*"):
        if path.is_file():
            copy(path, second / path.relative_to(GP2))
    # Keep the complete matched build graph, including the two shared
    # dependencies allowed by the standalone GP1 rule. Only source types
    # are eligible. Never traverse private builds, worlds or recordings.
    stage_shared(second.parent)
    for name in ("src/render/weapon_fx_assets.h", "scripts/catalog_bloom_gamma.py"):
        copy(GP1 / name, second.parent / "gp1" / name)
    for name in ("CMakeLists.txt", "tools/build-gamma-reference.py", "pal_disc.py",
                 "native/mission/surface_classes.txt", "verification/native-checks.py",
                 "verification/campaign/partial/story-07-rhino.pad"):
        copy(GP2 / name, second / name)
    for folder, extensions in (("editor", {".py"}), ("verification", {".cpp", ".hpp"}),
                               ("native/mission", {".py", ".cpp", ".hpp", ".inc", ".cmake", ".in", ".glsl"})):
        for path in sorted((GP2 / folder).rglob("*")):
            rel = path.relative_to(GP2)
            if path.suffix in extensions and not any(p.startswith(".") for p in rel.parts):
                copy(path, second / rel)


def stage_subtitles(tree):
    # Only these compiled tracks belong in the export. Never copy .local wholesale.
    for game in ("gp1", "gp2"):
        rel = Path(game) / ".local/subtitles" / f"{game}.en.gps"
        copy(GP2.parent / rel, tree / rel)


def check_source_inputs(tree, exported_shared):
    """Check the staged sources before the deliberate Python 3.10 edits."""
    root = GP2.parent
    paths = ["shared", "gp2/native/mission", "gp2/editor", "gp2/examples", "gp2/cmake",
             "gp2/config", "gp2/assets/cockpit", "gp2/assets/fonts", "gp2/assets/icons", "gp2/tools/author-*-cockpit.py",
             "gp2/tools/bundle-first-game-cockpit.py", "gp2/tools/import-hud-police-mark.py",
             "gp2/tools/build-gamma-reference.py",
             "gp2/verification/*.cpp", "gp2/verification/*.hpp"]
    # The original Beta 2 pin has its own GP1 source and profile schema.
    if exported_shared:
        paths += ["gp1/CMakeLists.txt", "gp1/src", "gp1/cmake", "gp1/config", "gp1/scripts",
                  "gp1/requirements.txt", "gp1/disc-tables.sha256", "gp1/assets/cockpit", "gp1/tests",
                  "gp2/host"]
    tracked = subprocess.check_output(["git", "-C", root, "ls-files", "-z", "--", *paths])
    if not tracked:
        raise ValueError("No tracked release inputs found in the development checkout")
    required = set(tracked.decode().split("\0")[:-1])
    required.update(("gp1/.local/subtitles/gp1.en.gps", "gp2/.local/subtitles/gp2.en.gps",
                     "gp2/CMakeLists.txt", "gp2/play", "gp2/GPed", "gp2/pal_disc.py",
                     "gp2/verification/native-checks.py", "gp2/verification/native-rhino-audio.cpp",
                     "gp2/verification/campaign/partial/story-07-rhino.pad"))
    missing = [name for name in sorted(required)
               if not (tree / name).is_file() or digest(tree / name) != digest(root / name)]
    if missing:
        raise ValueError("Missing or stale installer inputs:\n" + "\n".join(missing))
    return len(required)


PC_PRESENTATION = (
    "assets/menus/GPoliceMenus.bin",
    "assets/monitor/GPoliceMonitor.bin",
    "assets/monitor/GPoliceMonitor.motion",
    "assets/fonts/GPoliceMenuFonts.bin",
    "assets/hud/GPoliceHUD.bin",
)


def stage_pc_presentation(first, exported_shared):
    """Check the masters here. Only ship their compiled packs and digests."""
    if not exported_shared:
        return  # The pinned Beta 2 script never prepares development artwork.
    prepare = first / "scripts/prepare-dev.sh"
    contents = prepare.read_text()
    command = "bash scripts/prepare-presentation.sh\n"
    if contents.splitlines(keepends=True).count(command) != 1:
        raise ValueError("Review the changed PC presentation preparation step")
    subprocess.run(["python3", "tests/frontend_assets.py"], cwd=GP1, check=True)
    subprocess.run(["python3", "scripts/build_monitor_pack.py", "--check"], cwd=GP1, check=True)
    records = []
    for name in PC_PRESENTATION:
        expected = digest(GP1 / name)
        if not (first / name).is_file() or digest(first / name) != expected:
            raise ValueError(f"Missing or stale PC presentation pack {name}")
        records.append(f"{expected}  {name}\n")
    (first / "presentation.sha256").write_text("".join(records))
    prepare.write_text(contents.replace(command, "sha256sum --check presentation.sha256\n"))


def copy_pc_profile(first):
    # The pinned source installer can have an older GP1 configuration reader.
    # Keep its template consistent with that reader and GPed's feature check.
    target = first / "config/GPoliceNative.ini"
    copy(GP1 / "config/GPoliceNative.ini", target)
    if '"Graphics","Effects"' not in (first / "src/config_schema.inc").read_text():
        lines = target.read_text().splitlines(keepends=True)
        for i, line in enumerate(lines):
            if line.partition("=")[0].strip() == "Effects":
                start = i
                while start and lines[start-1].startswith(";"):
                    start -= 1
                del lines[start:i+1]
                target.write_text("".join(lines))
                break


def stage_notices(tree, docs, exported_shared):
    """Keep the project terms, credits and component notices with both source and package."""
    master = GP2.parent
    if not exported_shared:
        # The historical source predates the root terms and credits.
        for name in ("LICENSE.md", "CREDITS.md"):
            copy(master / name, tree / name)
    copy(HERE / "NOTICES.md", tree / "NOTICES.md")
    names = ["NOTICES.md", *(HERE / "notice-files.txt").read_text().splitlines()]
    entries = []
    for name in names:
        supplied = tree / name
        expected = (HERE if name == "NOTICES.md" else master) / name
        if not supplied.is_file() or digest(supplied) != digest(expected):
            raise ValueError(f"Missing or stale installer notice: {name}")
        entries.append(supplied.read_bytes())
    docs.mkdir(parents=True, exist_ok=True)
    (docs / "copyright").write_bytes(b"\n\n".join(entries))


def stage_sequel_artwork(second):
    """Ship the sequel's finished artwork. Setup makes none of it (AGENTS.md)."""
    for craft in ("havoc", "corsair", "raptor", "rhino"):
        name = f"assets/cockpit/{craft}-completion.json"
        if not (GP2 / name).is_file():
            raise ValueError(f"Missing cockpit {craft}-completion.json")
        copy(GP2 / name, second / name)
    for line in (GP2 / "tools/release-ui.sha256").read_text().splitlines():
        expected, name = line.split()
        if not (GP2 / name).is_file() or digest(GP2 / name) != expected:
            raise ValueError(f"Artwork checksum mismatch for {name}")
        copy(GP2 / name, second / name)


def desktop_entries(deb):
    """Put both games in the menu, each with its own icon from the packaged source."""
    folder = deb / "usr/share/applications"
    folder.mkdir(parents=True, exist_ok=True)
    for command, title, icon in (("gpolice-play", "G-Police: Recommissioned", "gp1/assets/icons/gpolice-recomp.png"),
                                 ("gpolice-woj", "G-Police: Weapons of Justice", "gp2/assets/icons/gpolice-woj.png")):
        icon = "usr/share/gpolice-recommissioned/source/" + icon
        if not (deb / icon).is_file():
            raise ValueError(f"Missing menu icon {icon}")
        (folder / (command + ".desktop")).write_text(
            f"[Desktop Entry]\nType=Application\nName={title}\nExec={command}\nIcon=/{icon}"
            "\nCategories=Game;\nTerminal=false\n")


def private_source(repo, revision):
    """Keep the public export pin unchanged during local qualification."""
    if not re.fullmatch(r"[0-9a-f]{40}", revision):
        raise ValueError("Use the full local commit hash for the private Beta 3 build")
    for obj, expected in ((revision, "commit"), (revision + ":shared", "tree")):
        kind = subprocess.run(["git", "-C", repo, "cat-file", "-t", obj],
                              capture_output=True, text=True)
        if kind.returncode or kind.stdout.strip() != expected:
            raise ValueError("Private Beta 3 requires a local commit containing shared/")
    return revision


def installer_files(deb, lib, upload, revision):
    """Generate matching package metadata, setup identification and desktop instructions."""
    control = (HERE / "control").read_text()
    guide = (HERE / "INSTALL.md").read_text()
    wrapper = (HERE / "install-beta-2.sh").read_text()
    name, package = "install-beta-2.sh", PACKAGE
    if revision is not None:
        name = "install-beta-3.sh"
        package = "gpolice-recommissioned_0.3.0-beta.3.pre1-1_all.deb"
        control = control.replace("Version: 0.2.0~beta.2-1", "Version: 0.3.0~beta.3~pre1-1")
        wrapper = wrapper.replace(PACKAGE, package).replace("Beta 2", "Private Beta 3")
        guide = guide.replace("0.2.0 Beta 2", "0.3.0-beta.3.pre1 (private Beta 3)")
        guide = guide.replace("install-beta-2.sh", name).replace("first Beta 2 session", "first session")
        guide = guide.replace("Download the Debian package", "Put the private Debian package")
        guide = guide.replace("download folder", "private package folder")
        guide = guide.replace("\n\n", "\n\n**Private qualification only. Do not distribute.** "
                              "Beta 2 settings and saves keep their existing locations. "
                              "Exit both games and back up the settings and save folders before upgrading.\n\n", 1)
        setup = lib / "setup.py"
        source = setup.read_text()
        if source.count("SOURCE_COMMIT = None") != 1:
            raise ValueError("Missing or ambiguous private setup stamp")
        setup.write_text(source.replace("SOURCE_COMMIT = None", f"SOURCE_COMMIT = {revision!r}"))
        (lib / "private-beta3.commit").write_text(revision + "\n")
    (deb / "DEBIAN").mkdir(exist_ok=True)
    (deb / "DEBIAN/control").write_text(control)
    (upload / name).write_text(wrapper)
    (upload / name).chmod(0o755)
    (upload / "INSTALL.md").write_text(guide)
    copy(upload / "INSTALL.md", deb / "usr/share/doc/gpolice-recommissioned/README.md")
    return package


def build(args):
    revision = getattr(args, "private_beta3", None)
    if revision is not None:
        revision = private_source(args.public, revision)
    out = args.output.resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    if out.exists():
        raise ValueError("Choose a new release output folder")
    with tempfile.TemporaryDirectory(dir=out.parent) as scratch:
        work = Path(scratch)
        upload = work / "upload"
        upload.mkdir()
        deb = work / "deb"
        lib = deb / "usr/share/gpolice-recommissioned"
        tree = lib / "source"
        tree.mkdir(parents=True)
        exported_shared = export(args.public, tree, work / "public.tar", revision)
        overlay_custom_maps(tree / "gp2")
        stage_subtitles(tree)
        first, second = tree / "gp1", tree / "gp2"
        for location in (lib, first / "scripts", second / "editor"):
            copy(HERE / "stream_hash.py", location / "stream_hash.py")
        for name in ("tools", "templates", "runtime/recomp32", "runtime/win32hle", "LICENSES", "LICENSE", "NOTICE"):
            copy(GP1 / "third_party/pcrecomp" / name, first / "third_party/pcrecomp" / name)
        copy(GP1 / "packaging/disc_source.py", lib / "disc_source.py")
        for name in ("assets/controllers", "assets/fonts/GPoliceMenuFonts.bin", "assets/fonts/ui", "assets/hud/GPoliceHUD.bin",
                     "assets/menus/GPoliceMenus.bin", "assets/monitor/GPoliceMonitor.bin", "assets/monitor/GPoliceMonitor.motion",
                     "assets/icons/gpolice-recomp.png", "assets/icons/gpolice-recomp.bmp"):
            copy(GP1 / name, first / name)
        copy_pc_profile(first)
        # The development checkout supplies the approved settings faces, where
        # the exported build reads them.
        faces = second / "native/common" if not exported_shared else None
        copy(SHARED / "SettingsFont.bin", (faces or tree / "shared") / "SettingsFont.bin")
        copy(GP1 / "src/SettingsTitles.bin", (faces or first / "src") / "SettingsTitles.bin")
        for name in ("native/mission/remaster_assets.py",
                     "native/mission/hud_emblems.cpp", "native/mission/main.cpp",
                     "assets/fonts", "assets/icons", "tools/release-ui.sha256"):
            copy(GP2 / name, second / name)
        stage_sequel_artwork(second)
        count = check_source_inputs(tree, exported_shared)
        stage_pc_presentation(first, exported_shared)
        print(f"Verified {count} installer inputs before compatibility patch")
        subprocess.run(["patch", "--batch", "--no-backup-if-mismatch", "--fuzz=0", "-s", "-p1", "-d", tree, "-i", HERE / "python310.patch"], check=True)
        copy(GP2 / "build/WOJMonitor.bin", lib / "WOJMonitor.bin")
        for line in (HERE / "wheels.sha256").read_text().splitlines():
            expected, name = line.split()
            path = args.wheels / name
            if not path.exists():
                path = GP1.parent / ".local/toolchain/python-wheels" / name
            if digest(path) != expected:
                raise ValueError(f"Wheel checksum mismatch for {name}")
            copy(path, lib / "wheels" / name)
        # An empty bank list explicitly selects sound from the verified disc.
        (second / "assets/audio").mkdir()
        (second / "assets/audio/index.json").write_text('{"format":1,"disc":"SCES-01625","archives":{}}\n')
        pin_lines = (HERE.parent / "remastered-sound.sha256").read_text().splitlines()
        pins = {name: checksum for checksum, name in map(str.split, pin_lines)}
        sounds = {}
        for game, root in (("gp1", GP1), ("gp2", GP2)):
            filename = f"{game}-remastered-sound.zip"
            archive = upload / filename
            if args.sound_packs:
                copy(args.sound_packs / filename, archive)
            else:
                folder = root / "assets/audio"
                if game == "gp1":
                    names = [f"GP1Audio{i}.bin" for i in range(8)]
                else:
                    banks = json.loads((folder / "index.json").read_bytes())["archives"]
                    if len(banks) != 120 or any(digest(folder / n) != h for n, h in banks.items()):
                        raise ValueError("Incomplete sequel audio")
                    names = ["index.json", *sorted(banks)]
                with ZipFile(archive, "x") as z:
                    for name in names:
                        z.write(folder / name, name, compress_type=ZIP_STORED if name.endswith(".zip") else ZIP_DEFLATED)
            if digest(archive) != pins[filename]:
                raise ValueError(f"{filename} differs from the approved sound pack. Supply the original ZIPs with --sound-packs.")
            with ZipFile(archive) as z:
                sounds[game] = dict(file=filename, sha256=pins[filename], members=z.namelist())
        (lib / "sounds.json").write_text(json.dumps(sounds, indent=2))
        copy(HERE / "setup.py", lib / "setup.py")
        for name in ("gpolice-setup", "gpolice-play", "gpolice-woj", "gpolice-editor"):
            copy(HERE / "launcher", deb / "usr/bin" / name)
        desktop_entries(deb)
        package = installer_files(deb, lib, upload, revision)
        stage_notices(tree, deb / "usr/share/doc/gpolice-recommissioned", exported_shared)
        for path in deb.rglob("*"):
            if not path.is_symlink():
                mode = path.stat().st_mode
                path.chmod(0o755 if path.is_dir() or mode & 0o111 else 0o644)
        subprocess.run(["dpkg-deb", "--root-owner-group", "-Zgzip", "-z4", "--build", deb, upload / package], check=True)
        files = sorted(upload.iterdir())
        (upload / "SHA256SUMS").write_text("".join(f"{digest(p)}  {p.name}\n" for p in files))
        upload.rename(out)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--public", required=True, type=Path)
    parser.add_argument("--private-beta3", metavar="COMMIT",
                        help="stage the private Beta 3 rehearsal from this full commit in the selected checkout")
    parser.add_argument("--wheels", required=True, type=Path)
    parser.add_argument("--sound-packs", type=Path, help="reuse the approved, version-independent sound ZIPs from this folder")
    parser.add_argument("output", type=Path)
    build(parser.parse_args())
