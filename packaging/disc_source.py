"""Find and import the supported original PC media for the Linux installer."""
import hashlib
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import wave

from import_disc import EXE_SHA, FILES, SECTOR, TRACKS, import_bin, import_drive, read_data_files, write_track


def cue_image(cue):
    if cue.stat().st_size > 1024 * 1024:
        raise ValueError("Invalid CUE sheet.")
    files = re.findall(r'^\s*FILE\s+(?:"([^"]+)"|(\S+))\s+BINARY\s*$',
                       cue.read_text(encoding="utf-8-sig", errors="replace"), re.I | re.M)
    if len(files) != 1:
        raise ValueError("This beta supports a single raw BIN per CUE. Use the original CD for other layouts.")
    name = (files[0][0] or files[0][1]).replace("\\", "/")
    if Path(name).is_absolute() or ".." in Path(name).parts:
        raise ValueError("Keep the BIN alongside its CUE.")
    return cue.parent / name


def copy_audio(folder, output):
    choices = {}
    for directory in (folder, folder / "audio"):
        if directory.is_dir():
            for file in directory.iterdir():
                if file.is_file() and file.suffix.lower() in (".wav", ".da"):
                    choices.setdefault(file.stem.upper(), []).append(file)
    for name, _, sectors in TRACKS:
        for file in choices.get(name, []):
            try:
                with wave.open(str(file), "rb") as wav:
                    frames = sectors * SECTOR // 4
                    if (wav.getnchannels(), wav.getsampwidth(), wav.getframerate(), wav.getnframes()) != (2, 2, 44100, frames):
                        continue
                    write_track(output, name, wav.readframes(frames), sectors)
                    break
            except (wave.Error, EOFError):
                continue
        else:
            raise ValueError(f"Missing original CD audio for {name}. Use the full BIN/CUE or CD, or supply the ten named WAV tracks alongside the ISO/folder or in its audio subfolder.")


def import_path(source, scratch, output):
    if source.is_dir():
        names = {p.name.upper(): p for p in source.iterdir() if p.is_file()}
        exe = names.get("GPOLICE.EXE")
        if not exe or hashlib.sha256(exe.read_bytes()).hexdigest() != EXE_SHA:
            raise ValueError("Folder needs the supported PC OEM v1.19.2 GPOLICE.EXE.")
        for name in FILES:
            if name not in names or not names[name].stat().st_size:
                raise ValueError(f"Missing original file {name}.")
            shutil.copyfile(names[name], output / name)
        copy_audio(source, output)
    elif source.is_block_device():
        if not shutil.which("cdparanoia"):
            raise ValueError("Install cdparanoia to read a physical CD.")
        import_drive(source, scratch, output)
    elif source.is_file() and source.suffix.lower() == ".iso":
        read_data_files(source, output)
        copy_audio(source.parent, output)
    elif source.is_file() and source.suffix.lower() in (".cue", ".bin", ".img"):
        import_bin(cue_image(source) if source.suffix.lower() == ".cue" else source, scratch, output)
    else:
        raise ValueError("Choose a supported BIN/CUE, ISO with audio, disc drive, or extracted CD folder.")


def images(folder):
    entries = sorted(folder.iterdir(), key=lambda p: p.name.casefold())
    if any(p.name.upper() == "GPOLICE.EXE" for p in entries):
        yield folder
    for ext in (".cue", ".bin", ".img", ".iso"):
        yield from (p for p in entries if p.suffix.lower() == ext and p.is_file())
    for sub in entries:
        if sub.is_dir() and not sub.name.startswith("."):
            try:
                if any(p.name.upper() == "GPOLICE.EXE" for p in sub.iterdir()):
                    yield sub
            except PermissionError:
                continue


def choose_source(explicit, folder, scratch, entered_path):
    def scan(candidates):
        for path in candidates:
            print("Checking " + str(path) + " ...", flush=True)
            try:
                with tempfile.TemporaryDirectory(dir=scratch) as tmp:
                    temp = Path(tmp)
                    data = temp / "files"
                    data.mkdir()
                    import_path(path, temp, data)
                    data.rename(scratch / "disc")
                print("Using " + str(path), flush=True)
                return True
            except (OSError, ValueError, wave.Error, EOFError, subprocess.CalledProcessError) as error:
                print("  Skipped: " + str(error), flush=True)
        return False
    def candidates(path):
        if path.is_dir():
            yield from images(path)
        else:
            yield path
    if explicit:
        if not scan(candidates(entered_path(explicit))):
            raise ValueError("No supported media found at --source.")
        return
    print("\nStep 1 of 2: choose the ORIGINAL GAME DISC (source files).")
    print("Use the original G-Police PC OEM v1.19.2 disc, BIN/CUE, or extracted CD with its music.")
    print("Searching disc drives and the installer folder: " + str(folder), flush=True)
    print("Press Ctrl+C during the search to enter a custom path instead.", flush=True)
    try:
        if scan(images(folder)) or scan(sorted(Path("/dev").glob("sr[0-9]*"))):
            return
        print("No suitable disc or image was found.")
    except KeyboardInterrupt:
        print("\nSearch stopped. Enter a custom source below.")
    print("Enter Q to cancel.")
    while True:
        value = input("Please input directory or disc image path: ").strip()
        if value.lower() == "q":
            raise SystemExit("Installation cancelled.")
        if value:
            try:
                if scan(candidates(entered_path(value))):
                    return
            except (OSError, ValueError) as error:
                print(error)
