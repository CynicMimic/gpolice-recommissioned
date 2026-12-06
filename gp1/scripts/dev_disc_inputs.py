"""Regenerate development fixtures and first-run defaults from the contributor's CD."""
import hashlib
import json
from pathlib import Path
import sys
from bloom_resources import Resources, decode_texture
from import_disc import EXE_SHA

ROOT = Path(__file__).resolve().parents[1]


def write_input(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_bytes(content)
    temporary.replace(path)


def main(media):
    exe = (media / "GPOLICE.EXE").read_bytes()
    if hashlib.sha256(exe).hexdigest() != EXE_SHA:
        sys.exit("Use the supported PC OEM v1.19.2 executable.")
    locations = json.loads((ROOT / "config/renderer-operand-locations.json").read_text())
    manifest = {"executable_sha256": EXE_SHA}
    for group, rows in locations.items():
        for row in rows:
            start = row.pop("offset")
            size = row.pop("length")
            row["bytes"] = exe[start:start + size].hex()
        manifest[group] = rows
    write_input(ROOT / "evidence/renderer-operand-manifest.json", json.dumps(manifest).encode())
    spec = json.loads((ROOT / "config/default-format.json").read_text())
    lines = []
    for row in spec["lines"]:
        if row is None:
            lines.append(b"")
        else:
            start, size, value = row
            lines.append(exe[start:start + size] + value.encode("ascii"))
    newline = b"\r\n" if spec["line_ending"] == "CRLF" else b"\n"
    cfg = newline.join(lines) + newline
    if hashlib.sha256(cfg).hexdigest() != spec["sha256"]:
        sys.exit("The reconstructed startup configuration failed its checksum.")
    write_input(ROOT / "config/native-default.cfg", cfg)

    resources = Resources(media)
    arrays = []
    for rid in (5513, 5512, 8126, 8127, 8128, 8129):
        data, _ = resources.get(rid)
        name = "bitmap" if rid == 5513 else f"palette_{rid}"
        values = ",".join(map(str, data))
        arrays.append(f"static const unsigned char gp_sumo_{name}[] = {{{values}}};")
    write_input(ROOT / "tests/fixtures/original_billboard.h", ("\n".join(arrays) + "\n").encode())
    width, height, rgba = decode_texture(resources, 7503)
    first_row = rgba[:width * 4]
    if (width, height) != (16, 16) or first_row * height != rgba:
        sys.exit("Unexpected tracer test texture.")
    pixels = ["{" + ",".join(map(str, first_row[i:i+4])) + "}" for i in range(0, len(first_row), 4)]
    header = "static const unsigned char row[16][4]={" + ",".join(pixels) + "};\n"
    write_input(ROOT / "tests/bloom_catalog_fixture.h", header.encode())


if __name__ == "__main__":
    main(Path(sys.argv[1]))
