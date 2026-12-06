#!/usr/bin/env python3
"""Compare native positions and outdoor light to saved retail 2 MiB RAM samples."""
import argparse
from collections import Counter, defaultdict
from functools import lru_cache
import json
import math
from pathlib import Path
from statistics import median
import struct

from disc_assets import MissionDisc
from pal_disc import DEFAULT_CUE
from world_assets import GROUP, GRID, GROUND, COMPACT_GROUND, full_vertices, outdoor_light, placements, polygons, rotate, u16, u32


def textured_packets(ram):
    layouts = {0x24: (7, 3, 8), 0x2c: (9, 4, 8), 0x34: (9, 3, 12), 0x3c: (12, 4, 12)}
    for p in range(4, len(ram) - 52, 4):
        layout = layouts.get(ram[p + 3] & 0xfc)
        if not layout:
            continue
        length, corners, stride = layout
        if ram[p - 1] != length:
            continue
        xy = [struct.unpack_from("<hh", ram, p + 4 + j * stride) for j in range(corners)]
        if not all(-512 < x < 768 and -512 < y < 768 for x, y in xy):
            continue
        for j, dest in enumerate(xy):
            uv = tuple(ram[p + 8 + j * stride:p + 10 + j * stride])
            yield uv, (p, dest, ram[p])


def check_ram(disc, path):
    ram = path.read_bytes()
    if len(ram) != 2 * 1024 * 1024:
        raise ValueError(f"{path} must be a raw retail 2 MiB RAM snapshot")
    get = lambda rid: disc.resource(GROUP, rid)
    ground = [tuple(round(v / 4096) * 4096 for v in row) for row in full_vertices(get(GROUND))]
    # The loaded resource table points at SHPs after the retail VRAM UV adjustment.
    @lru_cache(None)
    def shape(rid):
        data = get(rid)
        base = u32(ram, 0x40874 + 4 * rid) & 0x1fffff
        faces = []
        if u16(data, 0) == COMPACT_GROUND:
            vertices = ground
            for p in range(12, len(data), 16):
                faces.append((data[p + 4:p + 8], base + p + 8, None))
        else:
            vertices = full_vertices(data)
            for i, (p, kind, indices) in enumerate(polygons(data, set(disc.relocations(GROUP, rid)))):
                if kind == 2:
                    normal = struct.unpack_from("<3h", data, u16(data, 20) + 8 * i)
                    faces.append((indices, base + p + 12, (*normal, bool(u16(data, p) & 0x80))))
        return vertices, faces

    camera_ptr = u32(ram, 0xff560) & 0x1fffff
    focal = u32(ram, camera_ptr + 8)
    matrix = [v / 16384 for v in struct.unpack_from("<9h", ram, camera_ptr + 0x30)]
    camera = struct.unpack_from("<3i", ram, camera_ptr + 0x48)
    def camera_space(x, y, z):
        return [matrix[i] * x + matrix[i + 3] * y + matrix[i + 6] * z for i in range(3)]
    by_uv = defaultdict(list)
    for uv, observation in textured_packets(ram):
        by_uv[uv].append(observation)
    matched = {}
    for rid, (x, y, z, heading) in placements(get(GRID)):
        radius = math.dist((x, y, z), camera)
        ox, oy, oz = camera_space(x - camera[0], y - camera[1], z - camera[2])
        if not (0 < oz <= 200000 and abs(ox) < oz * .9 + 30000 and abs(oy) < oz * .75 + 45000):
            continue
        vertices, faces = shape(rid)
        screen = []
        for vx, vy, vz in vertices:
            rx, rz = rotate(vx, vz, heading)
            cx, cy, cz = camera_space(rx + x - camera[0], vy + y - camera[1], rz + z - camera[2])
            screen.append((160 + focal * cx / cz, 128 - focal * cy / cz) if cz > 0 else (9999, 9999))
        for ids, uv_pointer, surface in faces:
            matches = defaultdict(list)
            for j, idx in enumerate(ids):
                uv = tuple(ram[uv_pointer + 2 * j:uv_pointer + 2 * j + 2])
                for addr, observed, color in by_uv[uv]:
                    distance = math.dist(screen[idx], observed)
                    if distance < 2.2:
                        matches[addr].append((idx, distance, color))
            for addr, hits in matches.items():
                if len(hits) < 3 or len({h[0] for h in hits}) != len(hits):
                    continue
                quality = len(hits), -sum(h[1] for h in hits) / len(hits)
                if addr in matched and quality <= matched[addr][0]:
                    continue
                color = hits[0][2]
                light = outdoor_light(surface, heading) * 128
                matched[addr] = (quality, radius, surface is not None, color, abs(light - color))
    close = [e for q, radius, full, red, e in matched.values() if radius < 90000 and full and red < 130]
    pavement = Counter(red for _, radius, full, red, _ in matched.values() if radius < 90000 and not full)
    return {"file": path.name, "camera": camera, "focal_pixels": focal, "matched_packets": len(matched),
            "near_pavement_modulation": dict(pavement)}, close


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cue", type=Path, default=Path(DEFAULT_CUE))
    parser.add_argument("ram", type=Path, nargs="+")
    args = parser.parse_args()
    disc = MissionDisc(args.cue)
    samples, residuals = [], []
    for path in args.ram:
        sample, errors = check_ram(disc, path)
        samples.append(sample)
        residuals.extend(errors)
    print(json.dumps({"samples": samples, "near_model_packets": len(residuals),
                      "within_2": sum(e <= 2 for e in residuals), "within_5": sum(e <= 5 for e in residuals),
                      "median_absolute_error": median(residuals) if residuals else None}, indent=2))
