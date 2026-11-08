#!/usr/bin/env python3
"""Rebuild the native menu pack losslessly from its preserved PNG masters."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--output', type=Path, required=True,
                    help='New output file; refuses to overwrite an existing file')
args = parser.parse_args()
assets = ROOT / 'assets/menus'
manifest = json.loads((assets / 'manifest.json').read_text())
order = manifest['pack_order']
assert order == [1422, 1434, 1454, 6935, 1464, 2037]
pack = bytearray(b'GPMENU01' + struct.pack('<I', len(order)))
for ident in order:
    master = next(row['replacement'] for row in manifest['mapping'] if row['id'] == ident)
    path = assets / master['source_relative_path']
    assert hashlib.sha256(path.read_bytes()).hexdigest() == master['sha256'], path
    with Image.open(path) as image:
        assert image.size == (master['width'], master['height']), path
        pixels = image.convert('RGBA').tobytes('raw', 'BGRA')
    pack.extend(struct.pack('<5I', ident, master['width'], master['height'],
                            len(pixels), zlib.crc32(pixels)))
    pack.extend(pixels)
with args.output.open('xb') as output:
    output.write(pack)
print(hashlib.sha256(pack).hexdigest(), args.output)
