#!/usr/bin/env python3
"""Author the Rhino cockpit completion for wide screens and wide fields of view.

Maintenance tool (28 November 2026). It reads the PAL disc and writes
assets/cockpit/rhino-completion.json. The mission importer
(native/mission/cockpit_assets.py) converts the JSON into cockpit-completion.bin.
See docs/COCKPIT.md#the-rhino-completion-28-november-2026.

The PAL Rhino cockpit, SHP 3658, is a dashboard: a centre console, a fascia
whose top edge curves out to two corners, and a dark "ear" on each side. At
wider FOVs the whole dashboard floats with the road visible around and under it.
The Rhino's body, exterior SHP 782, has one wraparound windscreen (material 786)
with no pillars: its lower edge sweeps from the front, (±627, 520, 2377), round
the cab's corners in a strong curve, (±832, 498, 2204) and (±983, 606, 1682), to
the sides, (±1005, 678, 1425), rising gently toward the rear. At the user's
request (28 November 2026) the completion follows that edge and has no pillars:

  cowl      the dashboard's top edge, (12412, 37825) -> (17982, 34590) -> its
            corner (21373, -9799, 29856), carried on round each corner in a wide
            curve and back along the doors past the driver, rising gently. A
            rounded five-sided section: top, rounded inner lip, a fascia facing
            the driver, underside, outer face;
  backdrop  door panels under the cowl's inner edge tiled with the dashboard's
            panel texture 3664, skirts from each ear's rear edge out to the door,
            a hidden wall under each wing ahead of the ear's foot, the floor and a
            front wall under the dashboard. Drawn before SHP 3658 without depth,
            so it only fills what the PAL dashboard leaves open.

The cowl starts inside the dashboard's corner, so the PAL 4:3 view gains only the
backdrop where the road showed through small gaps. Every piece runs off the
side or bottom edge of the screen at any aspect ratio.

Checks before writing: the dashboard corner and ear-edge vertices used must exist
in SHP 3658 on the disc. --check verifies the committed file is reproducible.
"""
import argparse
import importlib.util
import json
from pathlib import Path
import sys

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / "native/mission"))
from pal_disc import DEFAULT_CUE  # noqa: E402
from disc_assets import MissionDisc  # noqa: E402
import world_assets as wa  # noqa: E402


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


corsair_tool = load("corsair_tool", ROOT / "tools/author-corsair-cockpit.py")
raptor_tool = load("raptor_tool", ROOT / "tools/author-raptor-cockpit.py")
bezier = corsair_tool.bezier

OUTPUT = ROOT / "assets/cockpit/rhino-completion.json"
GROUP = 8383                       # Story 21 Colony transmitter
COCKPIT = 3658
# render.cpp: glTranslated(29, 1935, 14317); no rotation. SHP 3658 space is eye space minus this.
OFFSET = np.array([29.0, 1935.0, 14317.0])
DASH_EDGE = [(12412, -9799, 37825), (17982, -9799, 34590)]
CORNER = np.array([21373, -9799, 29856.0])
EAR_EDGE = [(20779, -7417, 19809), (20138, -9799, 24036), (19490, -12151, 27333), (18990, -14049, 29356),
            (17982, -22565, 34942)]
PROFILE = [(0, 0), (-2300, -150), (-2700, -800), (-2500, -2400), (0, -2400)]
FLOOR_Y = -26000


def to_model(p):
    return [round(float(c), 2) for c in np.asarray(p, float) - OFFSET]


def check_vertices(disc):
    vertices = [np.array(v) + OFFSET for v in wa.full_vertices(disc.resource(GROUP, COCKPIT))]
    for target in DASH_EDGE + [tuple(CORNER)] + EAR_EDGE:
        if min(np.linalg.norm(v - target) for v in vertices) > 3:
            raise SystemExit(f"SHP {COCKPIT} has no vertex at eye position {target}")


def cowl_path(n=64):
    d = CORNER - np.array(DASH_EDGE[1], float)
    d /= np.linalg.norm(d)
    a = bezier(CORNER - d * 300, CORNER + d * 2600, np.array([25600, -9700, 27500]),
               np.array([26200, -9500, 20500]), n // 2)
    t = (a[-1] - a[-2]) / np.linalg.norm(a[-1] - a[-2])
    b = bezier(a[-1], a[-1] + t * 9000, np.array([26700, -8900, 2000]), np.array([26800, -8500, -16000]), n // 2)
    return np.vstack([a, b[1:]])


def cowl_rings():
    path = cowl_path()
    rings = []
    for i, c in enumerate(path):
        t = path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]
        outward = np.array([-t[2], 0.0, t[0]]) / np.hypot(t[0], t[2])
        rings.append([c + outward * a + np.array([0, b, 0]) for a, b in PROFILE])
    return rings


def author(disc):
    check_vertices(disc)
    raptor_tool.GROUP, raptor_tool.COCKPIT = GROUP, COCKPIT
    top = raptor_tool.mapped_mean(disc, 3662)      # the dashboard's light top surfaces
    fascia = raptor_tool.mapped_mean(disc, 3671)   # the dark side ears
    panel = raptor_tool.mapped_mean(disc, 3664)
    lip = [int(v * 0.9) for v in panel]
    dark = [int(v * 0.6) for v in fascia]
    floor = [int(v * 0.5) for v in panel]
    wall = [int(v * 0.65) for v in panel]
    skirt = [int(v * 0.6) for v in panel]
    tint = [158, 158, 168]
    faces = []

    def face(part, name, points, rgb, mirror=False, texture=None, uv=None):
        pts = [np.asarray(p, float) * (np.array([-1, 1, 1]) if mirror else 1) for p in points]
        if mirror:
            pts, uv = pts[::-1], (uv[::-1] if uv else uv)
        entry = {"part": part, "name": name + (" (left)" if mirror else " (right)"),
                 "vertices": [to_model(p) for p in pts], "rgb": rgb}
        if texture is not None:
            entry.update(texture=texture, uv=[c for pair in uv for c in pair], uv_mode="repeat")
        faces.append(entry)

    def door(name, quad, mirror):
        quad = [np.asarray(p, float) for p in quad]
        for k in range(1, len(quad) - 1):
            tri = [quad[0], quad[k], quad[k + 1]]
            face("backdrop", name, tri, tint, mirror, 3664, [(p[2] / 14000, -p[1] / 14000) for p in tri])

    rings = cowl_rings()
    inner = [r[3] for r in rings]
    edge = [np.array(e, float) for e in EAR_EDGE]
    face("backdrop", "floor", [(-32000, FLOOR_Y, -16000), (32000, FLOOR_Y, -16000),
                               (32000, FLOOR_Y, 48000), (-32000, FLOOR_Y, 48000)], floor)
    face("backdrop", "front wall under the dashboard", [(-22000, FLOOR_Y, 46000), (22000, FLOOR_Y, 46000),
                                                        (22000, -15000, 46000), (-22000, -15000, 46000)], wall)
    for mirror in (False, True):
        door("wall under the wing", [(21900, -12500, 29000), (21900, -12500, 46000),
                                     (21900, FLOOR_Y, 46000), (21900, FLOOR_Y, 29000)], mirror)
        for i, (a, b) in enumerate(zip(inner, inner[1:])):
            door(f"door panel {i}", [a, b, (b[0], FLOOR_Y, b[2]), (a[0], FLOOR_Y, a[2])], mirror)
        zs = np.array([p[2] for p in inner])
        at = lambda z: inner[int(np.argmin(np.abs(zs - z)))]
        for i, (a, b) in enumerate(zip(edge, edge[1:])):
            la, lb = at(a[2]), at(b[2])
            face("backdrop", f"ear skirt {i}", [a, b, (lb[0], b[1] - 300, b[2]), (la[0], a[1] - 300, a[2])], skirt, mirror)
    colours = [top, lip, fascia, dark, dark]
    for mirror in (False, True):
        for i in range(len(rings) - 1):
            for k in range(len(PROFILE)):
                face("cowl", f"cowl {i} side {k}", [rings[i][k], rings[i][(k + 1) % 5], rings[i + 1][(k + 1) % 5],
                                                    rings[i + 1][k]], colours[k], mirror)
    return faces, {"top 3662": top, "ears 3671": fascia, "panel 3664": panel}


def build(cue):
    disc = MissionDisc(cue)
    faces, colours = author(disc)
    return {
        "format": "WOJ Rhino cockpit completion 1",
        "about": "Authored 28 November 2026 for the user (Weapons of Justice). Completes the PAL Rhino "
                 "cockpit SHP 3658 for wide screens and wide fields of view, following the wraparound "
                 "windscreen of the exterior SHP 782. Generated by tools/author-rhino-cockpit.py; see docs/COCKPIT.md.",
        "cockpit": COCKPIT,
        "coordinates": "SHP 3658 model space; render.cpp translates by (29, 1935, 14317)",
        "eye": to_model((0, 0, 0)),
        "draw_order": ["backdrop (no depth, listed order)", "clear depth", "SHP 3658", "cowl"],
        "colour_sources": {"cowl top": "mapped texels of 3662", "cowl lip": "mapped texels of 3664",
                           "cowl fascia and underside": "mapped texels of 3671 (the ears)",
                           "doors": "PAL texture 3664, tiled", "values": colours},
        "faces": faces,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--cue", type=Path, default=DEFAULT_CUE)
    parser.add_argument("--check", action="store_true", help="verify the committed file is reproducible")
    args = parser.parse_args()
    text = json.dumps(build(args.cue), indent=1) + "\n"
    if args.check:
        same = OUTPUT.exists() and OUTPUT.read_text() == text
        print("reproducible" if same else "differs")
        sys.exit(0 if same else 1)
    OUTPUT.write_text(text)
    print(f"wrote {OUTPUT.relative_to(ROOT)} ({len(text)} bytes, {len(json.loads(text)['faces'])} faces)")


if __name__ == "__main__":
    main()
