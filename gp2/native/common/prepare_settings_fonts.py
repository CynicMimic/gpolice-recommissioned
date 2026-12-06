"""Prepare the existing GP1 interface and metallic menu faces for both native players."""
from io import BytesIO
from pathlib import Path
from zipfile import ZipFile
from PIL import Image, ImageDraw

output = Path(__file__).resolve().parent
fonts = output.parents[2] / "gp1" / "assets" / "fonts"

body = (fonts / "ui" / "GraphicsInterface.bin").read_bytes()
assert body[:8] == b"GPUIF001" and len(body) == 104 + 4096 * 1728
alpha = Image.frombytes("L", (4096, 1728), body[104:]).resize((1024, 432), Image.Resampling.LANCZOS)
advances = bytearray(body[8:104])
# These navigation marks have no printable slot in GP1's original body face.
for mark, points in [("<", [(35, 12), (11, 34), (35, 55)]), (">", [(11, 12), (35, 34), (11, 55)]),
                     ("^", [(5, 43), (23, 20), (41, 43)])]:
    i = ord(mark) - 32
    cell = Image.new("L", (64, 72))
    ImageDraw.Draw(cell).line(points, fill=255, width=7)
    alpha.paste(cell, (i % 16 * 64, i // 16 * 72))
    advances[i] = 12
(output / "SettingsFont.bin").write_bytes(b"GPUIF002" + advances + alpha.tobytes())

cell_w, cell_h = 128, 96
atlas = Image.new("LA", (8 * cell_w, 4 * cell_h))
widths = bytearray()
with ZipFile(fonts / "g-police-menu-font-v3.zip") as archive:
    for i in range(26):
        path = f"g-police-menu-font-v3/glyphs/{chr(65+i)}.png"
        glyph = Image.open(BytesIO(archive.read(path))).convert("RGBA")
        glyph = glyph.crop(glyph.getbbox())
        width = min(cell_w - 4, round(88 * glyph.width / glyph.height))
        glyph = glyph.resize((width, 88), Image.Resampling.LANCZOS).convert("LA")
        atlas.paste(glyph, (i % 8 * cell_w + 2, i // 8 * cell_h + 2))
        widths.append(width)
(output / "SettingsTitles.bin").write_bytes(b"GPTITLE1" + widths + atlas.tobytes())
