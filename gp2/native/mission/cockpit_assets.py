"""Convert the cockpit completions into the native mesh cache.

Inputs: assets/cockpit/havoc-completion.json (the first game's Havoc cockpit,
produced once by tools/bundle-first-game-cockpit.py) and
assets/cockpit/corsair-completion.json, raptor-completion.json and
rhino-completion.json (authored by tools/author-{corsair,raptor,rhino}-cockpit.py,
27-28 November 2026). Output: cockpit-completion.bin beside world.bin. The
renderer draws each part around its PAL cockpit SHP (3044 Havoc, 3851 Corsair,
3494 Raptor, 3658 Rhino) when [Display] Cockpit = completed.
The Corsair parts are written only for missions whose group carries SHP 3851 and
the exterior SHP 953, from which the hull seen through the canopy is built at
import time. See docs/COCKPIT.md.

Each face is converted exactly as world_assets.mesh_faces converts a PAL SHP
face: PAL flat colours expand by 4, Gouraud corners multiply the base colour by
their authored shade and shift by 2, and lit faces carry their face normal or,
for lit Gouraud faces, their corner normals.
"""
from array import array
from collections import defaultdict
import hashlib
import json
import math
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
BUNDLE = ROOT / "assets/cockpit/havoc-completion.json"
CORSAIR = ROOT / "assets/cockpit/corsair-completion.json"
RAPTOR = ROOT / "assets/cockpit/raptor-completion.json"
RHINO = ROOT / "assets/cockpit/rhino-completion.json"
MAGIC = b"WOJCKP2\0"
HAVOC_SHAPE, CORSAIR_SHAPE, RAPTOR_SHAPE, RHINO_SHAPE = 3044, 3851, 3494, 3658
# Bundled textures use IDs outside every PAL resource and HUD texture number.
TEXTURE_BASE = 0x7F000000
# Draw slots. Hull and backdrop are drawn without depth, in stored order, before
# the cockpit's depth clear, so the PAL cockpit always covers them.
BEFORE_CENTRE, AFTER_CENTRE, HULL, BACKDROP = 0, 1, 2, 3
# PAL camera-space eye in the cockpit SHP basis (render.cpp translates the Havoc
# cockpit by (-31,212,3403)). Authored additions face it.
EYE = (31.0, -212.0, -3403.0)
UNIT = 16384


def _sub(a, b):
    return [a[i] - b[i] for i in range(3)]


def _cross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def _dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def facing_normal(points, eye=EYE):
    """Unit-16384 normal by the PAL rule (v1-v0)x(v2-v0), turned toward the eye."""
    n = _cross(_sub(points[1], points[0]), _sub(points[2], points[0]))
    length = math.sqrt(_dot(n, n))
    if length == 0:
        raise ValueError("Degenerate cockpit face")
    centre = [sum(p[i] for p in points) / len(points) for i in range(3)]
    if _dot(n, _sub(eye, centre)) < 0:
        n = [-v for v in n]
    return [round(v * UNIT / length) for v in n]


class Mesh:
    def __init__(self):
        self.vertices = defaultdict(list)   # material -> [x,y,z,u,v,r,g,b] * 3 per triangle
        self.normals = defaultdict(list)    # material -> [nx,ny,nz,lit] per vertex

    def face(self, material, corners, normals):
        """corners: [(position, uv, rgb)], normals: one per corner."""
        for tri in ((0, 1, 2), (0, 2, 3))[:len(corners) - 2]:
            for k in tri:
                (x, y, z), (u, v), (r, g, b) = corners[k]
                self.vertices[material].append((x, y, z, u, v, r, g, b))
                self.normals[material].append(normals[k])

    def write(self, out):
        out.write(struct.pack("<I", len(self.vertices)))
        for material in sorted(self.vertices):
            packed = array("f", (c for vertex in self.vertices[material] for c in vertex))
            out.write(struct.pack("<iI", material, len(self.vertices[material])))
            out.write(packed.tobytes())
        values = array("h", (c for m in sorted(self.normals) for n in self.normals[m] for c in n))
        out.write(struct.pack("<I", len(values) // 4))
        out.write(values.tobytes())


def piece_mesh(piece, textures):
    scale = piece["scale"] / 256
    positions = [tuple(c * scale for c in v) for v in piece["vertices"]]
    mesh = Mesh()
    for i, face in enumerate(piece["faces"]):
        flags, indices = face["flags"], face["vertices"]
        kind, lit = flags & 7, int(bool(flags & 0x80))
        n = len(indices)
        if kind == 4 and flags & 0x80:
            normals = [(*piece["corner_normals"][k], lit) for k in face["normals"]]
        else:
            normals = [(*piece["face_normals"][i], lit)] * n
        if kind == 2:
            texture = textures[str(face["texture"])]
            w, h = texture["width"], texture["height"]
            # PC UVs span 0..255 across the texture; convert to texel centres.
            uv = [((face["uv"][2 * k] * w / 256 + .5) / w, (face["uv"][2 * k + 1] * h / 256 + .5) / h) for k in range(n)]
            rgb = [(1., 1., 1.)] * n
            material = TEXTURE_BASE + face["texture"]
        elif kind in (1, 4):
            base = face["rgb"]
            if kind == 4:
                rgb = [tuple(min(255, (v * shade) >> 2) / 255 for v in base) for shade in face["shades"]]
            else:
                rgb = [tuple(min(1., v * 4 / 255) for v in base)] * n
            uv = [(0., 0.)] * n
            material = -1
        else:
            raise ValueError(f"Unsupported cockpit face kind {kind} in {piece['id']}")
        mesh.face(material, [(positions[k], uv[c], rgb[c]) for c, k in enumerate(indices)], normals)
    return mesh


def extension_mesh(faces):
    mesh = Mesh()
    for face in faces:
        points = [tuple(p) for p in face["vertices"]]
        if "pal_rgb" in face:
            rgb = tuple(min(1., v * 4 / 255) for v in face["pal_rgb"])
        else:
            rgb = tuple(v / 255 for v in face["rgb"])
        normal = (*facing_normal(points), 1)
        mesh.face(-1, [(p, (0., 0.), rgb) for p in points], [normal] * len(points))
    return mesh


def texture_rgba(texture):
    # Six-bit palette entries expand as the PAL decoder does; keyed textures make index 0 clear.
    colours = [bytes((*(min(255, (c << 2) | (c >> 4)) for c in rgb), 0 if i == 0 and texture["keyed"] else 255))
               for i, rgb in enumerate(texture["palette"])]
    pixels = bytes.fromhex(texture["pixels"])
    if len(pixels) != texture["width"] * texture["height"] or max(pixels) >= len(colours):
        raise ValueError(f"Invalid bundled cockpit texture {texture['name']}")
    return b"".join(colours[p] for p in pixels)


def corsair_faces_mesh(faces, eye, textures):
    """Authored faces: flat colours or PAL textures, normals toward the eye.

    Texture UVs run 0..1 across one copy of the texture and become texel
    centres; with "uv_mode": "repeat" they are texture repeats and pass through
    unchanged (world textures are uploaded with GL_REPEAT)."""
    mesh = Mesh()
    for face in faces:
        points = [tuple(p) for p in face["vertices"]]
        rgb = tuple(v / 255 for v in face["rgb"])
        if "texture" in face:
            w, h = textures[face["texture"]][:2]
            raw = face["uv"]
            if face.get("uv_mode") == "repeat":
                uv = [(raw[2 * k], raw[2 * k + 1]) for k in range(len(points))]
            else:
                uv = [((raw[2 * k] * (w - 1) + .5) / w, (raw[2 * k + 1] * (h - 1) + .5) / h) for k in range(len(points))]
            material = face["texture"]
        else:
            uv, material = [(0., 0.)] * len(points), -1
        normal = (*facing_normal(points, eye), 1)
        mesh.face(material, [(p, uv[k], rgb) for k, p in enumerate(points)], [normal] * len(points))
    return mesh


def corsair_hull_mesh(disc, group, hull, eye_model):
    """SHP 953 as seen from the pilot's seat, in SHP 3851's basis.

    The exterior is scaled about hull["eye"] (SHP 953 units) into the cockpit's
    eye space, then taken into SHP 3851 model space with render.cpp's Corsair
    transform. Faces turned away from the eye are dropped and the rest are
    ordered far to near: the cockpit is fixed to the camera, so one order holds
    in every pose. Textured faces take their texture's mean colour, because
    their 4-bit dithering would be magnified sixteen-fold.
    """
    from presentation_assets import decode_texture
    import world_assets as wa
    data = disc.resource(group, hull["shape"])
    if hashlib.sha256(data).hexdigest() != hull["sha256"]:
        raise ValueError(f"SHP {hull['shape']} differs from the Corsair completion's pinned exterior")
    relocations = set(disc.relocations(group, hull["shape"]))
    textures = {}
    for p, kind, _ in wa.polygons(data, relocations):
        if kind in (2, 6):
            rid = wa.u32(data, p + 4)
            if rid in textures:
                continue
            if disc.resource_type(group, rid) == 2273:   # animated material: its first frame
                sequence = disc.resource(group, rid)
                offset = struct.unpack_from("<I", sequence)[0]
                textures[rid] = decode_texture(disc, wa.u32(sequence, offset), group)
            else:
                textures[rid] = decode_texture(disc, rid, group)
    batches, surfaces = wa.mesh_faces(data, relocations, None, textures)
    means = {}
    for rid, (w, h, rgba) in textures.items():
        opaque = [rgba[i:i + 3] for i in range(0, len(rgba), 4) if rgba[i + 3]]
        means[rid] = tuple(sum(c[k] for c in opaque) / len(opaque) / 255 for k in range(3))
    scale, centre = hull["scale"], hull["eye"]
    c, s = math.cos(CORSAIR_PITCH), math.sin(CORSAIR_PITCH)

    def model(p):   # eye space -> SHP 3851 space (inverse of render.cpp's transform)
        x, y, z = p[0], p[1] - CORSAIR_OFFSET[1], p[2] - CORSAIR_OFFSET[2]
        return (x, y * c + z * s, -y * s + z * c)

    triangles = []
    for material, batch in batches.items():
        if material in hull["omit_materials"]:
            continue
        for i in range(0, len(batch), 3):
            corners = batch[i:i + 3]
            surface = surfaces[material][i // 3]
            raw = surface if not isinstance(surface, list) else [sum(n[k] for n in surface) for k in range(3)]
            eye_pts = [tuple((v[k] - centre[k]) * scale for k in range(3)) for v in corners]
            middle = [sum(p[k] for p in eye_pts) / 3 for k in range(3)]
            if _dot(raw[:3], [-v for v in middle]) <= 0:
                continue   # faces away from the pilot
            rgb = means[material] if material != -1 else None
            points = [model(p) for p in eye_pts]
            n = model((raw[0], raw[1] + CORSAIR_OFFSET[1], raw[2] + CORSAIR_OFFSET[2]))
            length = math.sqrt(_dot(n, n)) or 1
            normal = (*[round(v * UNIT / length) for v in n], 1)
            triangles.append((math.sqrt(_dot(middle, middle)), points,
                              [rgb or tuple(v[5:8]) for v in corners], normal))
    mesh = Mesh()
    for _, points, rgbs, normal in sorted(triangles, key=lambda t: -t[0]):
        mesh.face(-1, [(p, (0., 0.), rgbs[k]) for k, p in enumerate(points)], [normal] * 3)
    return mesh


# render.cpp's Corsair cockpit transform: translate (0,1820,16850), pitch 400 units.
CORSAIR_OFFSET = (0.0, 1820.0, 16850.0)
CORSAIR_PITCH = 400 * 2 * math.pi / 65536


def corsair_parts(disc, group, path=CORSAIR):
    """Corsair parts for this mission, or none when its group lacks SHP 3851 or 953."""
    from presentation_assets import decode_texture
    bundle = json.loads(Path(path).read_text(encoding="utf-8"))
    if bundle.get("format") != "WOJ Corsair cockpit completion 1":
        raise ValueError("Unrecognised Corsair cockpit completion")
    resources = disc.group(group)
    if CORSAIR_SHAPE not in resources or bundle["hull"]["shape"] not in resources:
        return []
    eye = bundle["eye"]
    textures = {rid: decode_texture(disc, rid, group)
                for rid in {f["texture"] for f in bundle["faces"] if "texture" in f}}
    by_part = defaultdict(list)
    for face in bundle["faces"]:
        by_part[face["part"]].append(face)
    backdrop_flat = [f for f in by_part["backdrop"] if "texture" not in f]
    backdrop_textured = [f for f in by_part["backdrop"] if "texture" in f]
    return [(CORSAIR_SHAPE, HULL, bundle["hull"]["shape"], corsair_hull_mesh(disc, group, bundle["hull"], eye)),
            (CORSAIR_SHAPE, BACKDROP, 0, corsair_faces_mesh(backdrop_flat, eye, textures)),
            (CORSAIR_SHAPE, BACKDROP, 0, corsair_faces_mesh(backdrop_textured, eye, textures)),
            (CORSAIR_SHAPE, AFTER_CENTRE, 0, corsair_faces_mesh(by_part["hoop"] + by_part["rail"], eye, textures))]


def authored_parts(disc, group, path, shape, fmt):
    """An authored completion's parts for this mission, or none when its group lacks the cockpit SHP.

    Backdrop order: the flat faces (floor, front wall, skirts), then the textured
    walls, which never overlap the skirts on screen (the skirts end at the walls'
    top). Every other part ("frame", "cowl") is drawn after the PAL SHP."""
    from presentation_assets import decode_texture
    bundle = json.loads(Path(path).read_text(encoding="utf-8"))
    if bundle.get("format") != fmt:
        raise ValueError(f"Unrecognised cockpit completion {Path(path).name}")
    if shape not in disc.group(group):
        return []
    eye = bundle["eye"]
    textures = {rid: decode_texture(disc, rid, group)
                for rid in {f["texture"] for f in bundle["faces"] if "texture" in f}}
    backdrop = [f for f in bundle["faces"] if f["part"] == "backdrop"]
    after = [f for f in bundle["faces"] if f["part"] != "backdrop"]
    return [(shape, BACKDROP, 0, corsair_faces_mesh([f for f in backdrop if "texture" not in f], eye, textures)),
            (shape, BACKDROP, 0, corsair_faces_mesh([f for f in backdrop if "texture" in f], eye, textures)),
            (shape, AFTER_CENTRE, 0, corsair_faces_mesh(after, eye, textures))]


def raptor_parts(disc, group, path=RAPTOR):
    """Raptor parts for this mission, or none when its group lacks SHP 3494."""
    return authored_parts(disc, group, path, RAPTOR_SHAPE, "WOJ Raptor cockpit completion 1")


def rhino_parts(disc, group, path=RHINO):
    """Rhino parts for this mission, or none when its group lacks SHP 3658."""
    return authored_parts(disc, group, path, RHINO_SHAPE, "WOJ Rhino cockpit completion 1")


def export_cockpit_completion(output_path, bundle_path=BUNDLE, disc=None, group=None):
    bundle = json.loads(Path(bundle_path).read_text(encoding="utf-8"))
    if bundle.get("format") != "WOJ cockpit completion 1":
        raise ValueError("Unrecognised cockpit completion bundle")
    textures = bundle["textures"]
    pieces = {p["role"]: p for p in bundle["pieces"]}
    before = [f for f in bundle["extension"] if f["draw"] == "before_centre"]
    after = [f for f in bundle["extension"] if f["draw"] == "after_bottom"]
    # First-game order: additions, centre, top, bottom, console closures, left, right.
    order = [(HAVOC_SHAPE, BEFORE_CENTRE, 0, extension_mesh(before)),
             (HAVOC_SHAPE, AFTER_CENTRE, pieces["top"]["id"], piece_mesh(pieces["top"], textures)),
             (HAVOC_SHAPE, AFTER_CENTRE, pieces["bottom"]["id"], piece_mesh(pieces["bottom"], textures)),
             (HAVOC_SHAPE, AFTER_CENTRE, 0, extension_mesh(after)),
             (HAVOC_SHAPE, AFTER_CENTRE, pieces["left"]["id"], piece_mesh(pieces["left"], textures)),
             (HAVOC_SHAPE, AFTER_CENTRE, pieces["right"]["id"], piece_mesh(pieces["right"], textures))]
    if disc is not None:
        order += corsair_parts(disc, group) + raptor_parts(disc, group) + rhino_parts(disc, group)
    with Path(output_path).open("wb") as out:
        out.write(MAGIC)
        out.write(struct.pack("<I", len(textures)))
        for rid, texture in sorted(textures.items(), key=lambda item: int(item[0])):
            out.write(struct.pack("<iII", TEXTURE_BASE + int(rid), texture["width"], texture["height"]))
            out.write(texture_rgba(texture))
        out.write(struct.pack("<I", len(order)))
        for shape, slot, source, mesh in order:
            out.write(struct.pack("<III", shape, slot, source))
            mesh.write(out)
    return {"meshes": len(order), "textures": len(textures),
            "triangles": sum(len(v) // 3 for *_, m in order for v in m.vertices.values())}
