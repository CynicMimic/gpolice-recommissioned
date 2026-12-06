"""GP3DSP orbital regions, compound placements, camera-centred SHPs and star vectors."""
from array import array
from collections import defaultdict
from dataclasses import dataclass
from functools import lru_cache
import hashlib
import math
import struct

from disc_assets import form1_data


def orbital_radius(half_extent):
    return ((half_extent >> 8) * 28378) >> 6


@dataclass(frozen=True)
class SpaceRegion:
    center: tuple
    half_extent: int

    @property
    def radius(self):
        return orbital_radius(self.half_extent)

    def contains(self, point):
        delta = ((int(coordinate)-centre)>>12 for coordinate,centre in zip(point,self.center))
        return sum(value*value for value in delta) <= (self.radius>>12)**2


@dataclass(frozen=True)
class SpaceInstance:
    model: int
    position: tuple
    matrix: tuple
    region: int = -1
    compound: int = -1
    piece: int = -1
    mode: int = 0
    lods: tuple = ()


@dataclass(frozen=True)
class SpaceScene:
    regions: tuple
    objects: tuple
    background: tuple
    stars: tuple


def sine(angle):
    # Equivalent to the resident 1025-entry quarter-wave Q12 table.
    return 4 * round(4096 * math.sin((angle >> 4) * math.tau / 4096))


def scaled_product(a, b):
    # GP3DSP biases the signed product according to operand sign bits, even for zero.
    return (a * b + (-8192 if (a ^ b) < 0 else 8192)) >> 14


def rotation(yaw, pitch, roll):
    """Exact signed Q14 model basis built by GP3DSP's 0x800ce468."""
    sy, cy = sine(yaw), sine(yaw + 16384)
    right, up, forward = (cy, 0, -sy), (0, 16384, 0), (sy, 0, cy)
    if pitch:
        sp, cp = sine(pitch), sine(pitch + 16384)
        up = (scaled_product(sy, sp), cp, scaled_product(cy, sp))
        forward = (scaled_product(sy, cp), -sp, scaled_product(cy, cp))
    if roll:
        sr, cr = sine(roll), sine(roll + 16384)
        right, up = (
            ((right[0]*cr + up[0]*sr) >> 14, scaled_product(up[1], sr),
             (right[2]*cr + up[2]*sr) >> 14),
            ((up[0]*cr - right[0]*sr) >> 14, scaled_product(up[1], cr),
             (up[2]*cr - right[2]*sr) >> 14),
        )
    return right + up + forward


def relative_position(offset, matrix, origin=(0, 0, 0)):
    # 0x800cebe0 shifts each 64-bit product before addition.
    return tuple(origin[i] + sum((axis * factor) >> 14
                                 for axis, factor in zip(offset, matrix[i::3])) for i in range(3))


@lru_cache(maxsize=1)
def star_points(disc):
    with disc.track.open("rb") as image:
        overlay = form1_data(image, *disc.files["GP3DSP.BIN"])
    if hashlib.sha256(overlay).hexdigest() != "06feafe9d44bca0062b8b27c94c3f9764f7d00bd48dd5336a0f502ed5f659e48":
        raise ValueError("Unexpected PAL GP3DSP overlay")
    result = []
    for i in range(371):
        point = struct.unpack_from("<3h", overlay, 0x3067c + i * 8)
        shade = 100 + (i + 1) * 17
        rgb = (shade << 16) | (shade << 8) | shade | 0x505050
        result.append((*point, rgb & 255, (rgb >> 8) & 255, (rgb >> 16) & 255))
    return tuple(result)


def read_space_scene(disc, group):
    if (disc.resource_type(group, 8727), disc.resource_type(group, 8728)) != (0x22c6, 0x22c7):
        raise ValueError(f"Missing orbital sector resources in group {group}")
    data = disc.resource(group, 8727)
    sky = disc.resource(group, 8728)
    regions, objects, background = [], [], []
    region_count, = struct.unpack_from("<I", data, 4)
    for region_index, (region,) in enumerate(struct.iter_unpack("<I", data[8:8 + 4*region_count])):
        center_and_extent = struct.unpack_from("<4i", data, region + 4)
        regions.append(SpaceRegion(center_and_extent[:3], center_and_extent[3]))
        count, = struct.unpack_from("<I", data, region + 24)
        for compound_index in range(count):
            base = region + 52 + 236 * compound_index
            compound_id, *origin = struct.unpack_from("<I3i", data, base + 4)
            matrix = rotation(*struct.unpack_from("<3h", data, base + 38))
            compound = disc.resource(group, compound_id)
            pieces, = struct.unpack_from("<I", compound, 4)
            if pieces > 16 or len(compound) != 8 + 24 * pieces:
                raise ValueError(f"Invalid orbital compound {compound_id}")
            for piece in range(pieces):
                primary, alternate, dx, dy, dz, flags = struct.unpack_from("<II3iI", compound, 8 + 24*piece)
                model = alternate if flags & 1 else primary
                if model:
                    position = relative_position((dx, dy, dz), matrix, origin)
                    lods = []
                    shape = model
                    while shape:
                        if any(previous == shape for previous, _ in lods):
                            raise ValueError(f"Cyclic orbital SHP detail chain at {shape}")
                        raw = disc.resource(group, shape)
                        flags, = struct.unpack_from("<H", raw)
                        if not flags & 0x100:
                            lods.append((shape, 0x7fffffff))
                            break
                        next_shape, distance = struct.unpack_from("<Ii", raw, 40)
                        lods.append((shape, distance))
                        shape = next_shape
                    objects.append(SpaceInstance(model, position, matrix, region_index,
                                                 compound_index, piece, lods=tuple(lods)))
    count, = struct.unpack_from("<I", sky, 4)
    if len(sky) != 8 + 48*count:
        raise ValueError(f"Invalid orbital background for group {group}")
    for i in range(count):
        base = 8 + 48*i
        model, yaw, pitch, roll = struct.unpack_from("<I3h", sky, base)
        distance, = struct.unpack_from("<i", sky, base + 12)
        mode, = struct.unpack_from("<h", sky, base + 34)
        matrix = rotation(yaw, pitch, roll)
        position = relative_position((0, 0, distance), matrix)
        background.append(SpaceInstance(model, position, matrix, mode=mode))
    return SpaceScene(tuple(regions), tuple(objects), tuple(background), star_points(disc))


def bake_space_mesh(instances, models):
    """Transform shared SHP mesh_faces() batches using the authored full three-axis pose."""
    batches = defaultdict(lambda: array("f"))
    for obj in instances:
        for material, vertices in models[obj.model].items():
            batch = batches[material]
            for x, y, z, *surface in vertices:
                position = tuple(origin + (x*right + y*up + z*forward)/16384
                                 for origin, right, up, forward in zip(
                                     obj.position, obj.matrix[:3], obj.matrix[3:6], obj.matrix[6:]))
                batch.extend((*position, *surface))
    return batches


def surface_modulation(surface, matrix):
    if surface is None or not surface[3]:
        return 127
    normal = surface[:3]
    world = relative_position(normal, matrix)
    # GP3DSP supplies Q12 light direction, RGB255 and ambient RGB40 to the GTE.
    lambert = max(0, (-2365*world[0] + 2364*world[1] - 2365*world[2]) >> 14)
    light = (40 << 4) + ((4080*lambert) >> 12)
    return min(255, (127*light) >> 12)


def export_space_sky(scene, models, path, surfaces):
    from world_assets import put_mesh

    with path.open("wb") as out:
        out.write(b"WOJSKY3\0")
        # Original OT slots 0x405 and 0x404 are drawn in descending order.
        for mode in (1, 0):
            put_mesh(out, bake_space_mesh((o for o in scene.background if o.mode == mode), models))
        out.write(struct.pack("<I", len(scene.stars)))
        for point in scene.stars:
            out.write(struct.pack("<3h3Bx", *point))
        out.write(struct.pack("<I", len(scene.regions)))
        variants = {}
        for index, region in enumerate(scene.regions):
            compounds = defaultdict(list)
            for obj in scene.objects:
                if obj.region == index:
                    compounds[obj.compound].append(obj)
            out.write(struct.pack("<4iI", *region.center, region.radius, len(compounds)))
            for parts in compounds.values():
                out.write(struct.pack("<I", len(parts)))
                for part in parts:
                    out.write(struct.pack("<3i9hH", *part.position, *part.matrix, len(part.lods)))
                    for model, distance in part.lods:
                        if model not in models:
                            raise ValueError(f"Missing orbital detail SHP {model}")
                        key = (model,part.matrix)
                        variant = variants.setdefault(key,len(variants))
                        out.write(struct.pack("<IiI", model, distance, variant))
        out.write(struct.pack("<I",len(variants)))
        for model,matrix in variants:
            colour = bytearray()
            for material,faces in sorted(surfaces[model].items()):
                for face in faces:
                    corners = face if isinstance(face,list) else (face,face,face)
                    colour.extend(surface_modulation(corner,matrix) for corner in corners)
            out.write(struct.pack("<II",model,len(colour)))
            out.write(colour)
        # The three rotating field pieces use per-frame normals and tint.
        for model in (4305,4352,4359,4362,4364,4366,4368,4369):
            normals=[]
            for material,faces in sorted(surfaces[model].items()):
                for face in faces:
                    corners=face if isinstance(face,list) else (face,face,face)
                    normals.extend((*v[:3],int(bool(v[3]))) if v else (0,0,0,0) for v in corners)
            out.write(struct.pack("<II",model,len(normals)))
            for normal in normals:out.write(struct.pack("<4h",*normal))
