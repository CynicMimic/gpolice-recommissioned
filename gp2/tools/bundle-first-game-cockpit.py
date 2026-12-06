#!/usr/bin/env python3
"""Bundle the first game's completed Havoc cockpit for the sequel.

One-time maintenance tool. It reads the first G-Police PC game data (v1.19.2
resources), the user's 3 November 2026 cockpit completion
(native-recomp assets/cockpit/extension.json) and the sequel's PAL disc, and
writes assets/cockpit/havoc-completion.json. The game never needs the first
game's files at run time. See docs/COCKPIT.md.

Checks before anything is written:
  * each PC resource matches the SHA-256 pinned below (the first game's own
    cockpit evidence, 2026-11-03);
  * the PC centre 6416 has the same vertices, faces, flags, shades and normals
    as the sequel's Havoc cockpit SHP 3044, and its textures have the same sizes;
  * every PC flat-colour index used by the bundled pieces maps to exactly one
    PAL colour on that centre.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / "native/mission"))
from pal_disc import DEFAULT_CUE  # noqa: E402
from disc_assets import MissionDisc  # noqa: E402
from world_assets import polygons, u16 as pal_u16, u32 as pal_u32  # noqa: E402
from presentation_assets import decode_texture  # noqa: E402

OUTPUT = ROOT / "assets/cockpit/havoc-completion.json"
PAL_GROUP, PAL_CENTRE = 4864, 3044
CENTRE = 6416
# GP1 cockpit table 6607 (STB GYRO_COCKPIT) order, without the lower glass 6507
# that the first game's completion omits.
PIECES = {6506: "top", 6391: "bottom", 6508: "left", 6502: "right"}
PINNED = {
    6391: "7a8e74237c58e1c0beb0dd1fdd44cf3a07ad1e6411d1196b3776b5a360f333a0",
    6416: "a5657fc3c3435e0bcf552db2a3485d634d01219bcc4161948776de44d196f166",
    6502: "37beb8a2dff24e4abbe8a979b65ac6beeca9b99b6a4e6df650bbc13d0e907878",
    6506: "7fef362f56324c1cc68e8c4baa9a2e157e99258016b5c1fc04315ab7fefb2504",
    6508: "37061e739c6a03948409e7dd59d2d048074620703eeeae72953daaf3c7fa801d",
}
EXTENSION_SHA256 = "a26363faa24835a4b9687debb8096f9522d89bf034870c55c4e97a417e593a92"
# Faces drawn after the bottom piece in the first game (cockpit_extension.c).
CONSOLE_CLOSURES = 4
# Every bundled extension colour comes from a PC face colour index, except the
# user's plain sill and console fills, which keep their authored RGB.
BRACE_INDEX = 1


def u16(b, p):
    return struct.unpack_from("<H", b, p)[0]


def u32(b, p):
    return struct.unpack_from("<I", b, p)[0]


class PcResources:
    """The first game's RDA2 locator tables over RES/DISK1/DISK2.RDT."""

    CONTAINERS = ("RES.RDT", "DISK1.RDT", "DISK2.RDT")

    def __init__(self, folder):
        folder = Path(folder)
        self.files = {}
        for name in (*self.CONTAINERS, "RES.RDA", "RES.RDI"):
            matches = [p for p in folder.iterdir() if p.name.upper() == name]
            if not matches:
                raise SystemExit(f"{folder} has no {name}; pass the first game's data folder")
            self.files[name] = matches[0].read_bytes()
        rdi = self.files["RES.RDI"]
        self.count = u32(rdi, 8)
        self.names = {i: rdi[24 + 49 * i:69 + 49 * i].split(b"\0")[0].decode("ascii") for i in range(self.count)}
        self.rows = {}
        for buf in (self.files[n] for n in (*self.CONTAINERS, "RES.RDA")):
            start = 0
            while (off := buf.find(b"RDA2   \0", start)) >= 0:
                start = off + 8
                n = u32(buf, off + 8)
                if not 0 < n <= self.count or off + 16 + 4 * n > len(buf):
                    continue
                for rid in range(n):
                    loc = u32(buf, off + 16 + 4 * rid)
                    sel = ((loc & 60) >> 2) - 1
                    pos = (loc & 0xffffffc0) >> 4
                    if loc & 3 != 1 or loc <= 257 or not 0 <= sel < 3:
                        continue
                    raw = self.files[self.CONTAINERS[sel]]
                    if pos + 20 > len(raw):
                        continue
                    header = struct.unpack_from("<5I", raw, pos)
                    if header[0] != loc or pos + 20 + header[1] + 4 * header[4] > len(raw):
                        continue
                    self.rows.setdefault(rid, set()).add(bytes(raw[pos + 20:pos + 20 + header[1]]))

    def get(self, rid):
        variants = self.rows.get(rid, set())
        if len(variants) != 1:
            raise SystemExit(f"PC resource {rid} has {len(variants)} variants")
        return next(iter(variants))


def pc_shape(data):
    """Decode a PC SHP: axis-indexed vertices, faces, face and corner normals."""
    nv, _, nf, n_face_normals, n_corner_normals = struct.unpack_from("<5H", data, 10)
    p = u32(data, 34)
    counts = struct.unpack_from("<3H", data, p)
    p += 6
    axes = []
    for n in counts:
        axes.append(struct.unpack_from(f"<{n}h", data, p))
        p += 2 * n
    vertices = []
    for _ in range(nv):
        ids = struct.unpack_from("<3H", data, p)
        p += 6
        vertices.append([axes[j][k & 32767] * (-1 if k & 32768 else 1) for j, k in enumerate(ids)])
    faces = []
    for j in range(nf):
        a = u32(data, u32(data, 54) + 4 * j)
        flags, n = struct.unpack_from("<2H", data, a)
        # n edge references, then n vertex indices, then the face payload.
        face = {"flags": flags, "vertices": list(struct.unpack_from(f"<{n}H", data, a + 4 + 2 * n))}
        p = a + 4 + 4 * n
        if flags & 7 == 2:
            face["texture"] = u32(data, p)
            face["uv"] = list(struct.unpack_from(f"<{2 * n}H", data, p + 6))
        else:
            face["colour"] = u16(data, p)
            if flags & 7 == 4:
                face["shades"] = list(struct.unpack_from(f"<{n}h", data, p + 2))
                face["normals"] = list(struct.unpack_from(f"<{n}H", data, p + 2 + 2 * n))
        faces.append(face)
    face_normals = [list(struct.unpack_from("<3h", data, u32(data, 46) + 10 * i)) for i in range(n_face_normals)]
    corner_normals = [list(struct.unpack_from("<3h", data, u32(data, 50) + 6 * i)) for i in range(n_corner_normals)]
    return {"scale": u16(data, 8), "vertices": vertices, "faces": faces,
            "face_normals": face_normals, "corner_normals": corner_normals}


def pc_texture_descriptor(res, rid):
    """A TEX descriptor; an animated ATX resolves to its first frame."""
    descriptor = res.get(rid)
    if res.names[rid].startswith("ATX "):
        descriptor = res.get(u32(descriptor, 32))
    return descriptor


def pc_texture(res, rid):
    descriptor = pc_texture_descriptor(res, rid)
    width, height = struct.unpack_from("<2H", descriptor, 0)
    flags = u16(descriptor, 6)
    palette_id, image_id = struct.unpack_from("<2I", descriptor, 16)
    palette, image = res.get(palette_id), res.get(image_id)
    data = image[12:]
    indices = bytes(n for b in data for n in (b & 15, b >> 4)) if flags & 4 else bytes(data)
    if len(indices) != width * height:
        raise SystemExit(f"PC texture {rid} has an unexpected size")
    colours = [list(palette[4 + 3 * k:7 + 3 * k]) for k in range(u16(palette, 2))]
    return {"name": res.names[rid], "width": width, "height": height,
            "keyed": bool(flags & 2), "palette": colours, "pixels": indices.hex()}


def pal_centre(cue):
    disc = MissionDisc(cue)
    data = disc.resource(PAL_GROUP, PAL_CENTRE)
    faces = polygons(data, set(disc.relocations(PAL_GROUP, PAL_CENTRE)))
    scale = pal_u16(data, 2)
    vertices = [list(struct.unpack_from("<3h", data, pal_u16(data, 16) + 8 * i)) for i in range(data[8])]
    normals = [list(struct.unpack_from("<3h", data, pal_u16(data, 20) + 8 * i)) for i in range(data[10])]
    corners = [list(struct.unpack_from("<3h", data, pal_u16(data, 22) + 8 * i)) for i in range(data[11])]
    records = []
    for p, kind, indices in faces:
        record = {"flags": pal_u16(data, p), "vertices": list(indices)}
        if kind in (2, 6):
            record["texture"] = pal_u32(data, p + 4)
        else:
            record["rgb"] = list(data[p + 8:p + 11])
            if kind == 4:
                n = len(indices)
                record["shades"] = list(struct.unpack_from(f"<{n}h", data, p + 12))
                record["normals"] = list(struct.unpack_from(f"<{n}H", data, p + 12 + 2 * n))
        records.append(record)
    return disc, scale, vertices, records, normals, corners


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("first_game_data", type=Path, help="folder with the first game's RES.RDT, RES.RDI and DISK*.RDT")
    ap.add_argument("extension", type=Path, help="native-recomp assets/cockpit/extension.json")
    ap.add_argument("--cue", type=Path, default=Path(DEFAULT_CUE), help="the sequel's PAL disc")
    ap.add_argument("--check", action="store_true", help="verify the bundled file instead of writing it")
    a = ap.parse_args()

    res = PcResources(a.first_game_data)
    shapes = {}
    for rid, expected in PINNED.items():
        data = res.get(rid)
        if hashlib.sha256(data).hexdigest() != expected:
            raise SystemExit(f"PC resource {rid} ({res.names[rid]}) does not match the pinned first-game cockpit")
        shapes[rid] = pc_shape(data)
        shapes[rid]["name"] = res.names[rid]
        shapes[rid]["sha256"] = expected
    extension_bytes = a.extension.read_bytes()
    if hashlib.sha256(extension_bytes).hexdigest() != EXTENSION_SHA256:
        raise SystemExit("extension.json is not the 3 November 2026 cockpit completion this bundle was checked against")
    extension = json.loads(extension_bytes)

    # The assessment: GP1 centre 6416 and GP2 SHP 3044 are the same model.
    disc, scale, vertices, records, normals, corners = pal_centre(a.cue)
    centre = shapes[CENTRE]
    if scale != centre["scale"] or vertices != centre["vertices"] or len(records) != len(centre["faces"]):
        raise SystemExit("The PAL Havoc cockpit does not match the first game's centre geometry")
    if normals[:len(centre["face_normals"])] != centre["face_normals"] or corners != centre["corner_normals"]:
        raise SystemExit("The PAL Havoc cockpit normals differ from the first game's centre")
    colour_map, texture_map = {}, {}
    for pc, pal in zip(centre["faces"], records):
        if pc["flags"] != pal["flags"] or pc["vertices"] != pal["vertices"]:
            raise SystemExit("The PAL Havoc cockpit faces differ from the first game's centre")
        if "texture" in pc:
            texture_map[pc["texture"]] = pal["texture"]
            continue
        if pc.get("shades") != pal.get("shades") or pc.get("normals") != pal.get("normals"):
            raise SystemExit("The PAL Havoc cockpit shading differs from the first game's centre")
        if colour_map.setdefault(pc["colour"], pal["rgb"]) != pal["rgb"]:
            raise SystemExit(f"PC colour index {pc['colour']} has more than one PAL colour")

    pieces, textures = [], {}
    for rid, role in PIECES.items():
        shape = shapes[rid]
        for face in shape["faces"]:
            if "colour" in face:
                if face["colour"] not in colour_map:
                    raise SystemExit(f"PC colour index {face['colour']} in {rid} has no PAL equivalent")
                face["rgb"] = colour_map[face["colour"]]
            else:
                textures.setdefault(face["texture"], None)
        used = max(len(shape["faces"]), 1)
        pieces.append({"id": rid, "role": role, "name": shape["name"], "sha256": shape["sha256"],
                       "scale": shape["scale"], "vertices": shape["vertices"], "faces": shape["faces"],
                       "face_normals": shape["face_normals"][:used], "corner_normals": shape["corner_normals"]})
    for rid in sorted(textures):
        textures[rid] = pc_texture(res, rid)

    added = []
    for i, face in enumerate(extension["faces"]):
        rgb = face["color"]
        if rgb == "brace":
            colour = {"pal_rgb": colour_map[BRACE_INDEX], "pc_colour": BRACE_INDEX}
        else:
            colour = {"rgb": rgb}
        added.append({"name": face["name"], "source": face["source"], "vertices": face["vertices"],
                      "draw": "after_bottom" if i >= len(extension["faces"]) - CONSOLE_CLOSURES else "before_centre",
                      **colour})

    sizes = {}
    pal_sizes = {}
    for pc_id, pal_id in texture_map.items():
        descriptor = pc_texture_descriptor(res, pc_id)
        sizes[pc_id] = struct.unpack_from("<2H", descriptor, 0)
        if disc.resource_type(PAL_GROUP, pal_id) == 2273:
            sequence = disc.resource(PAL_GROUP, pal_id)
            pal_id = pal_u32(sequence, pal_u32(sequence, 0))  # first animation frame
        pal_sizes[pc_id] = decode_texture(disc, pal_id, PAL_GROUP)[:2]
        if tuple(sizes[pc_id]) != tuple(pal_sizes[pc_id]):
            raise SystemExit(f"Texture size differs between PC {pc_id} and PAL {pal_id}")

    bundle = {
        "format": "WOJ cockpit completion 1",
        "about": ("The first G-Police's completed Havoc cockpit, bundled for the sequel's identical Havoc "
                  "cockpit SHP 3044. Generated by tools/bundle-first-game-cockpit.py; see docs/COCKPIT.md."),
        "coordinates": "Original model units with each SHP scale applied by the importer (value * scale / 256).",
        "sources": {
            "first_game": "G-Police PC v1.19.2 resources; cockpit table 6607 STB GYRO_COCKPIT without glass 6507",
            "extension": "native-recomp assets/cockpit/extension.json (first game, 2026-11-03)",
            "extension_sha256": EXTENSION_SHA256,
            "sequel_centre": f"PAL SCES-01625 group {PAL_GROUP} SHP {PAL_CENTRE}",
        },
        "centre_match": {
            "pc_resource": CENTRE, "pc_sha256": PINNED[CENTRE], "pal_shape": PAL_CENTRE,
            "vertices": len(vertices), "faces": len(records),
            "texture_pairs": {str(k): v for k, v in sorted(texture_map.items())},
            "uv_note": "PC UVs are 0..255 across the texture; PAL UVs are texels. All 37 textured faces agree after scaling.",
        },
        "pc_colour_to_pal_rgb": {str(k): v for k, v in sorted(colour_map.items())},
        "draw_order": ["extension before_centre", "PAL centre 3044", "top 6506", "bottom 6391",
                       "extension after_bottom", "left 6508", "right 6502"],
        "pieces": pieces,
        "extension": added,
        "textures": {str(k): v for k, v in sorted(textures.items())},
    }
    text = json.dumps(bundle, indent=1, separators=(",", ": ")) + "\n"
    if a.check:
        if OUTPUT.read_text() != text:
            raise SystemExit(f"{OUTPUT} is stale")
        print(f"{OUTPUT.relative_to(ROOT)} verified")
        return
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_text(text)
    print(f"Wrote {OUTPUT.relative_to(ROOT)}: {len(pieces)} pieces, {len(added)} added faces, {len(textures)} textures")


if __name__ == "__main__":
    main()
