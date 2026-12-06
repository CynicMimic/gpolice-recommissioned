#!/usr/bin/env python3
"""Import GP1's original target cursor into private GP2 runtime data.

Uses the GP1 native engine_texture.c decoding contract, not the cockpit
decoder (which handles a different palette/colour-key case).
"""
import argparse
import hashlib
import importlib.util
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[1]
PINNED = {
    1465: "39553f9ddf83c010bdd8337cd7dee9a6d161bf5d0deb6e041fec2dc08b392403",
    1466: "5562f5115fdd5e11732db17eabfed47d3aa524b389a027919c6dd6fa8f977e72",
    1467: "8ac5599101fe5bb944325bffdd3f6e59d09f40b272a934b3a45593cb53e8924d",
}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("first_game_data", type=Path)
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    spec = importlib.util.spec_from_file_location("pc_resources", ROOT / "tools/bundle-first-game-cockpit.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    resources = module.PcResources(args.first_game_data)
    records = {rid: resources.get(rid) for rid in PINNED}
    for rid, data in records.items():
        if hashlib.sha256(data).hexdigest() != PINNED[rid]:
            raise SystemExit(f"GP1 cursor resource {rid} differs from the reviewed v1.19.2 source")
    bmp, pal, tex = (records[i] for i in (1465, 1466, 1467))
    width, height, _, flags = struct.unpack_from("<4H", tex)
    count, pal_id, bmp_id = struct.unpack_from("<3I", tex, 12)
    assert (width, height, flags, count, pal_id, bmp_id) == (32, 32, 5, 13, 1466, 1465)
    assert len(pal) == 4 + count * 3 and len(bmp) == 12 + width * height // 2
    indices = [n for b in bmp[12:] for n in (b & 15, b >> 4)]
    assert max(indices) < count
    rgba = bytes(c for i in indices for c in (*[v << 2 for v in pal[4+i*3:7+i*3]], 0 if i == 0 else 255))
    out = ROOT / ".local/ui/gp1-menu-cursor.rgba"
    if args.check:
        if not out.exists() or out.read_bytes() != rgba:
            raise SystemExit("Private cursor is missing or differs; rerun without --check")
    else:
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(rgba)
    print(f"GP1 cursor: {len(rgba)} bytes, SHA-256 {hashlib.sha256(rgba).hexdigest()}")


if __name__ == "__main__":
    main()
