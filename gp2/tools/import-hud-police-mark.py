#!/usr/bin/env python3
"""Import the keyed geometry of the original GP1 PC loading logo for the GP2 HUD."""
import argparse
import hashlib
import importlib.util
from pathlib import Path
import struct
from tempfile import NamedTemporaryFile

ROOT = Path(__file__).resolve().parents[1]
DESTINATION = ROOT / ".local/ui/gp1-police-mark.bin"
MASK_HASH = "d3df4de05d065c5463f89ceed962c093b94ec6b2d288e7b0252f6b3e4c4583bf"


def loading_mask(folder):
    from PIL import Image
    spec = importlib.util.spec_from_file_location("pc_resources", ROOT / "tools/bundle-first-game-cockpit.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    archive = module.PcResources(folder)
    strip = Image.new("L", (3 * 127, 127))
    for column, rid in enumerate((2037, 2040, 2043)):
        tex = archive.get(rid)
        width, height, _, flags = struct.unpack_from("<4H", tex)
        count, _, bitmap_id = struct.unpack_from("<3I", tex, 12)
        bmp = archive.get(bitmap_id)
        if (width, height, flags, bitmap_id) != (128, 128, 1, rid - 2) or len(bmp) != 12 + width * height:
            raise SystemExit(f"Unexpected GP1 loading tile {rid}")
        indices = bmp[12:]
        if max(indices) >= count:
            raise SystemExit(f"Invalid palette reference in GP1 loading tile {rid}")
        alpha = Image.frombytes("L", (width, height), indices).point([0] + [255] * 255)
        # Routine 458EA4 draws 127x127 from (0,1). The unused last column
        # would introduce a false vertical slit at each texture seam.
        strip.paste(alpha.crop((0, 1, 127, 128)), (column * 127, 0))
    bounds = strip.getbbox()
    if bounds != (31, 3, 298, 127):
        raise SystemExit("Unexpected loading emblem footprint")
    mask = strip.crop(bounds).tobytes()
    if hashlib.sha256(mask).hexdigest() != MASK_HASH:
        raise SystemExit("The loading tile key does not match the reviewed PC OEM v1.19.2 artwork")
    return mask


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("first_game_data", type=Path, help="GP1 PC OEM v1.19.2 RES.RDI and archive folder")
    parser.add_argument("--check", action="store_true", help="compare the private cache against the source tiles")
    args = parser.parse_args()
    mask = loading_mask(args.first_game_data)
    if args.check:
        if not DESTINATION.is_file() or DESTINATION.read_bytes() != mask:
            raise SystemExit("Private police mark is missing or differs. Rerun without --check.")
    else:
        DESTINATION.parent.mkdir(parents=True, exist_ok=True)
        with NamedTemporaryFile(dir=DESTINATION.parent, delete=False) as out:
            out.write(mask)
            temporary = Path(out.name)
        temporary.replace(DESTINATION)
    print(f"{DESTINATION} (267x124, SHA-256 {MASK_HASH})")


if __name__ == "__main__":
    main()
