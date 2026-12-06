#!/usr/bin/env python3
"""Derive desktop/window icons from the approved PNG; optionally install them."""
from pathlib import Path
import argparse
import hashlib
import io
import json
import os
import shutil
import struct
import subprocess
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / 'assets/icons'
SIZES = (16, 22, 24, 32, 48, 64, 96, 128, 256, 512, 1024)


def outputs():
    with Image.open(ASSETS / 'gpolice-recomp.png') as source:
        source = source.convert('RGBA')
        if source.size != (1254, 1254) or source.getchannel('A').getextrema() != (0, 255):
            raise ValueError('Expected the approved 1254-square transparent master')
        for size in SIZES:
            # Pillow resizes RGBA through premultiplied alpha, avoiding dark halos.
            icon = source.resize((size, size), Image.Resampling.LANCZOS)
            stream = io.BytesIO()
            icon.save(stream, format='PNG')
            yield f'hicolor/{size}x{size}/apps/gpolice-recomp.png', stream.getvalue()
            if size == 256:
                # Explicit BITMAPV4 alpha masks: no optional PNG decoder at runtime.
                pixels = icon.transpose(Image.Transpose.FLIP_TOP_BOTTOM).tobytes('raw', 'BGRA')
                dib = struct.pack('<IiiHHIIiiII', 108, size, size, 1, 32, 3,
                                  len(pixels), 2835, 2835, 0, 0)
                dib += struct.pack('<IIIII', 0x00ff0000, 0x0000ff00, 0x000000ff,
                                   0xff000000, 0x73524742) + bytes(48)
                yield 'gpolice-recomp.bmp', struct.pack('<2sIHHI', b'BM', 122 + len(pixels), 0, 0, 122) + dib + pixels


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='Verify derived assets without writing')
    parser.add_argument('--install', action='store_true', help='Install the existing desktop icon ID for this user')
    args = parser.parse_args()
    if args.check and args.install:
        parser.error('--check and --install are mutually exclusive')
    manifest = {}
    for name, data in outputs():
        path = ASSETS / name
        if args.check:
            if not path.is_file() or path.read_bytes() != data:
                raise SystemExit(f'Icon differs; run scripts/build_app_icons.py: {name}')
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        manifest[name] = hashlib.sha256(data).hexdigest()
    if args.install:
        data_home = Path(os.environ.get('XDG_DATA_HOME', str(Path.home() / '.local/share')))
        if not data_home.is_absolute():
            raise SystemExit('XDG_DATA_HOME must be absolute')
        theme = data_home / 'icons/hicolor'
        for size in SIZES:
            name = f'{size}x{size}/apps/gpolice-recomp.png'
            target = theme / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(ASSETS / 'hicolor' / name, target)
        cache = shutil.which('gtk-update-icon-cache')
        if cache:
            subprocess.run([cache, '--force', '--ignore-theme-index', str(theme)], check=True)
    print(json.dumps({'source_sha256': hashlib.sha256((ASSETS/'gpolice-recomp.png').read_bytes()).hexdigest(),
                      'files': manifest, 'checked': args.check, 'installed': args.install}, indent=2))


if __name__ == '__main__':
    main()
