#!/usr/bin/env python3
"""Build the private native Mission 1 asset directory from the owner's PAL disc."""
import argparse
import hashlib
import os
from pathlib import Path
import stat as filemode
import struct
import tempfile

from import_lock import lock_exclusive
from disc_assets import MissionDisc, ROOT, form1_data
from collision_assets import authored_substitutions, export_collision, placed_records
from steering_assets import export_steering
from ambient_traffic_assets import export_ambient
from catalog import catalog, movie_catalog
from pal_disc import BOOT_HASH, BOOT_NAME, BOOT_SIZE, DEFAULT_CUE, checked_member, data_track
from presentation_assets import export_presentation
from remaster_assets import INDEX as AUDIO_INDEX
from frontend_assets import export_frontend
from attract_assets import attract_catalog, export_attract_marker
from map_light_assets import export_world
from gamma_assets import export_gamma
from hierarchy_assets import export_hierarchies
from cockpit_assets import BUNDLE as COCKPIT_BUNDLE, CORSAIR as CORSAIR_COCKPIT, RAPTOR as RAPTOR_COCKPIT, RHINO as RHINO_COCKPIT, export_cockpit_completion

def orbital_cache(disc,mission):
    # The loader's final RES.RDT read replaces the top of the MAING image.
    # The 50-sector cache is aligned on absolute disc sectors.
    start=disc.files['RES.RDT'][0]
    last=start+max((offset+20+size-1)//2048 for offset,size in disc.group(mission.group).values())
    first=(last//50*50-start)*2048
    if first<0 or first+50*2048>len(disc.archive):
        return b''
    # SCES_016.25 80018a30–58 selects the collision capacity before any
    # drawable is allocated. Read the comparisons from the verified boot.
    with disc.track.open('rb') as stream:
        boot=checked_member(stream,disc.files,BOOT_NAME,BOOT_SIZE,BOOT_HASH)
    base=2048-struct.unpack_from('<I',boot,24)[0]
    def immediate(pc):
        return struct.unpack_from('<H',boot,base+pc)[0]
    capacity=immediate(0x80018a54 if mission.selector==immediate(0x80018a34) else 0x80018a50)
    return struct.pack('<4sI',b'ORC1',capacity)+disc.archive[first:first+50*2048]

def export_program(disc,mission,stage):
    profiles = [rid for rid in disc.group(mission.group) if disc.resource_type(mission.group,rid)==1733]
    shapes={old for old,_,_,_,_ in authored_substitutions(disc,mission.group)}
    # Class 16 uses an orbital compound at +16, not a damaged city shape.
    shapes.update(struct.unpack_from("<I",s,off+12)[0] for s,off in placed_records(disc,mission.group,16))
    for rid in (mission.script_id,mission.objective_id,*profiles,*sorted(shapes)):
        (stage/f"{rid}.bin").write_bytes(disc.resource(mission.group,rid))
    title = mission.title if mission.title==mission.database_name else f"{mission.title} — {mission.database_name}"
    (stage/"mission.txt").write_text(f"{title}\n{mission.script_id} {mission.objective_id}\n", encoding="utf-8")
    if mission.category == "movie":
        (stage/"cinematic").write_text(f"{18+mission.number}\n", encoding="utf-8")
    if mission.grid_id is None:
        # Private source bytes for the PAL loader/allocator's untouched orbital
        # drawable depth. No RAM capture or actor-specific values enter assets.
        with disc.track.open('rb') as image:
            (stage/'orbital-residue.bin').write_bytes(form1_data(image,*disc.files['MAING.BIN']))
        cache=orbital_cache(disc,mission)
        if cache:
            (stage/'orbital-cache.bin').write_bytes(cache)


def _inventory(root):
    """Detect changes to the published files without rereading a whole world on F5."""
    digest = hashlib.sha256()

    def visit(folder):
        with os.scandir(folder) as entries:
            for entry in sorted(entries, key=lambda item: item.name):
                info = entry.stat(follow_symlinks=False)
                # mission_loading prepares this separately after every load.
                # font_assets verifies the pack and links or copies it here.
                if (folder == root and entry.name == "fonts.bin" and
                        (filemode.S_ISLNK(info.st_mode) or filemode.S_ISREG(info.st_mode))):
                    continue
                name = os.fsencode(entry.name)
                digest.update(struct.pack("<I", len(name)) + name)
                if filemode.S_ISDIR(info.st_mode):
                    digest.update(b"D")
                    visit(entry.path)
                    digest.update(b"E")
                elif filemode.S_ISREG(info.st_mode):
                    digest.update(b"F")
                    digest.update(f"{info.st_size}:{info.st_mtime_ns}:{info.st_ctime_ns}".encode())
                else:
                    raise ValueError("Unexpected link or special file in mission cache")
    visit(root)
    return digest.hexdigest().encode() + b"\n"


def _complete(out, receipt):
    if out.is_symlink() or not out.is_dir() or receipt.is_symlink() or not receipt.is_file():
        return False
    try:
        with receipt.open("rb") as stream:
            expected = stream.read(66)
        return len(expected) == 65 and _inventory(out) == expected
    except (OSError, ValueError):
        return False


def _publish(stage, out, receipt):
    # Keep the receipt outside the tree copied into editor missions. Stage
    # everything before displacing an old directory, even on a full disk.
    pending = stage.parent / "receipt"
    pending.write_bytes(_inventory(stage))
    previous = None
    if out.exists():
        previous = Path(tempfile.mkdtemp(dir=out.parent, prefix=".damaged-")) / out.name
        out.rename(previous)
    try:
        stage.rename(out)
        pending.replace(receipt)
    except OSError:
        if not stage.exists():
            out.rename(stage)
        if previous is not None:
            previous.rename(out)
        raise


def prepare(cue, cache, category="story", number=1, progress=None):
    track = data_track(cue).resolve()
    stat = track.stat()
    signature = hashlib.sha256(f"{track}:{stat.st_size}:{stat.st_mtime_ns}:{category}:{number}".encode())
    modules = ("import_mission.py", "attract_assets.py", "frontend_assets.py", "gamma_assets.py", "disc_assets.py", "world_assets.py", "presentation_assets.py", "music_assets.py",
               "catalog.py", "debrief_assets.py", "urban_regions.py", "space_assets.py", "collision_assets.py", "steering_assets.py", "vehicle_assets.py", "ambient_traffic_assets.py", "hierarchy_assets.py", "fragment_assets.py", "cockpit_assets.py",
               "map_light_assets.py")
    sources = [Path(__file__).resolve().with_name(name) for name in (*modules, "remaster_assets.py")]
    sources.append(AUDIO_INDEX)
    for source in [*sources, ROOT / "pal_disc.py", COCKPIT_BUNDLE, CORSAIR_COCKPIT, RAPTOR_COCKPIT, RHINO_COCKPIT]:
        signature.update(source.read_bytes())
    out = cache / signature.hexdigest()[:20]
    receipt = out.with_suffix(".ready")
    # Complete directories are published by a single rename. A warm F5 can
    # therefore use this exact revision while a different kit is importing.
    # A miss still waits for the writer and checks again under its lock.
    if _complete(out, receipt):
        if progress: progress(8)
        return out
    cache.mkdir(parents=True, exist_ok=True)
    with (cache / "import.lock").open("a") as lock:
        lock_exclusive(lock)
        if _complete(out, receipt):
            if progress: progress(8)
            return out
        if (out.is_symlink() or (out.exists() and not out.is_dir()) or
                receipt.is_symlink() or (receipt.exists() and not receipt.is_file())):
            raise ValueError("Mission cache path is blocked")
        disc = MissionDisc(cue)
        choices = attract_catalog(disc) if category == "attract" else movie_catalog(disc) if category == "movie" else catalog(disc)
        mission = next((m for m in choices if m.category==category and m.number==number),None)
        if mission is None:
            raise ValueError("Unknown PAL mission selection")
        with tempfile.TemporaryDirectory(dir=cache) as tmp:
            stage = Path(tmp) / "mission"
            stage.mkdir()
            export_program(disc,mission,stage)
            if progress: progress(1)
            if category=="attract":export_attract_marker(disc,mission,stage)
            export_presentation(disc, stage, mission)
            if progress: progress(2)
            export_frontend(disc, stage)
            if progress: progress(3)
            export_world(disc, stage / "world.bin", mission)
            if progress: progress(4)
            export_hierarchies(disc, mission.group, stage / "hierarchy.bin")
            if progress: progress(5)
            export_collision(disc, mission.group, mission.grid_id, stage / "collision.bin")
            if progress: progress(6)
            export_steering(disc, stage, mission)
            export_ambient(disc, stage, mission)
            if progress: progress(7)
            # The first game's completed Havoc cockpit, bundled in the repository, and
            # the authored Corsair completion with its hull from this mission's SHP 953,
            # and the authored Raptor and Rhino completions.
            export_cockpit_completion(stage / "cockpit-completion.bin", disc=disc, group=mission.group)
            export_gamma(disc, mission.group, stage / "gamma.bin")
            _publish(stage, out, receipt)
            if progress: progress(8)
    return out


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cue", type=Path, default=Path(os.environ.get("WOJ_CUE", DEFAULT_CUE)))
    parser.add_argument("--cache", type=Path, default=ROOT / ".local/native-mission")
    route=parser.add_mutually_exclusive_group()
    route.add_argument("--mission", type=int, choices=range(1,31), metavar="1..30")
    route.add_argument("--bonus", type=int, choices=range(1,16), metavar="1..15")
    route.add_argument("--movie", type=int, choices=range(1,9), metavar="1..8")
    route.add_argument("--attract", type=int, choices=range(1,5), metavar="1..4")
    args = parser.parse_args()
    print(prepare(args.cue, args.cache, "attract" if args.attract else "movie" if args.movie else "bonus" if args.bonus else "story", args.attract or args.movie or args.bonus or args.mission or 1))
