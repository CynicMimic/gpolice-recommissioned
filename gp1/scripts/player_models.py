"""Build the two player shadow meshes from the local disc's SHP resources."""

from pathlib import Path


def generate(resources, decode_mesh, output):
    parts = {
        "havoc": [(6300, (0, 0, 0)), (6368, (-675, -113, -222)), (6381, (675, -113, -222))],
        "venom": [(6512, (0, 0, 0)), (6513, (-900, 687, 1087)), (6514, (900, 687, 1087))],
    }
    lines = [
        "/* Generated from original OEM local media; coordinate units are native. */",
        "#ifndef GP_SHADOW_MODELS_H", "#define GP_SHADOW_MODELS_H", "#include <stdint.h>",
        "typedef struct {unsigned nv,nt; const double (*v)[3]; const uint16_t (*t)[3];} GPShadowSource;",
    ]
    for name, components in parts.items():
        vertices, triangles = [], []
        for resource_id, origin in components:
            mesh = decode_mesh(resources.get(resource_id)[0])
            base = len(vertices)
            for point in mesh["vertices_raw"]:
                vertices.append([x * mesh["shape_scale"] / 256 + offset for x, offset in zip(point, origin)])
            for face in mesh["faces"]:
                v = face["vertices"]
                triangles.extend((base + v[0], base + v[i], base + v[i+1]) for i in range(1, len(v)-1))
        for kind, ctype, rows in (("vertices", "double", vertices), ("triangles", "uint16_t", triangles)):
            values = ",".join("{" + ",".join(map(str, point)) + "}" for point in rows)
            lines.append(f"static const {ctype} {name}_{kind}[][3]={{{values}}};")
        lines.append(f"static const GPShadowSource {name}_source={{ {len(vertices)}, {len(triangles)}, {name}_vertices, {name}_triangles }};")
    Path(output).write_text("\n".join([*lines, "#endif", ""]))
