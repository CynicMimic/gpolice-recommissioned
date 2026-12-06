#!/usr/bin/env python3
"""Install the approved private menu prints for the native frontend."""
import argparse
import hashlib
import os
from pathlib import Path
import struct
from tempfile import TemporaryDirectory
import zlib

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
PACK = 'menu-scenes-v1'
MASTERS = {
    'res18-havoc-title': '66bf46ce718ecfc1ba2e295b7c492cb60ab5ed7171af1879a5172c8cad8f02fa',
    'res18-havoc-no-title': '184edb2d4dd081a16e356cb257feb70add1d44ec94c27afd3fabcd21a5cb3d1a',
    'res272-corsair-pursuit': 'c8e52618312373ebb5b6d7733b56e5319d4ffc3ac97607457a34cce4dbfee9f5',
    'res273-raptor-bay-menu': 'fcfac57cba647685b07b5ed5154429b866e544668858f2f76de23a309741cd95',
    'res273-raptor-bay-clean': '0b3e26e8724cc3e69988c8736415cee94432fa9c10c8c954e43aaefe71355c95',
    'res274-venom-hangar-menu': 'da2a00a2d1fdbc87ef02746ef8645739d24e56fc79e3c63001311c7cd87d6f2d',
    'res274-venom-hangar-clean': '76181fa2aa42fe2739476c2be99e6344b5173568a2d2020df0ad6232a0e58efc',
}


def live_monitor(image):
    # The weapon review draws its selected rotating SHP in this monitor. Continue
    # its own phosphor and graticule beneath that model. The border and all four
    # corner brackets are outside the patch. Sample each row for its scanline.
    left, top, right, bottom = 213, 145, 907, 826
    pixels = image.load()
    for x in range(left, right):
        vertical, baseline = pixels[x, 131], pixels[110, 131]
        for y in range(top, bottom):
            # Graticule colours vary in both directions. Sample the vertical
            # trace above the walker, and the horizontal trace to its left.
            if x < 247 and (y < 165 or y > 796):
                continue  # Original white bracket tips.
            row = pixels[110, y]
            pixels[x, y] = tuple(min(255, max(0, a+b-c)) for a,b,c in zip(row,vertical,baseline))
    return image


def install(source, destination):
    for name, digest in MASTERS.items():
        path = source / f'{name}-2560x1920.png'
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f'Unexpected master: {path.name}')
    destination.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=destination.parent, prefix='.menu-scenes-') as tmp:
        stage = Path(tmp)
        for rid, name in [(18,'res18-havoc-title'), (272,'res272-corsair-pursuit'),
                          (273,'res273-raptor-bay-menu'), (1273,'res273-raptor-bay-menu'),
                          (274,'res274-venom-hangar-menu')]:
            with Image.open(source / f'{name}-2560x1920.png') as image:
                rgb = image.convert('RGB')
            if rid == 1273:
                live_monitor(rgb)
            with (stage / f'{rid}.bin').open('wb') as packed:
                packed.write(struct.pack('<8sI', b'WOJMENU1', rid))
                for level in range(7):
                    size = (40 << level, 30 << level)
                    plane = rgb if size == rgb.size else rgb.resize(size, Image.Resampling.LANCZOS)
                    data = plane.tobytes()
                    packed.write(struct.pack('<I', zlib.crc32(data)))
                    packed.write(data)
        if not destination.exists():
            try:
                os.rename(stage, destination)
                return
            except OSError:
                if not destination.is_dir():
                    raise
        for file in stage.iterdir():
            file.replace(destination / file.name)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path, nargs='?', default=ROOT/'.local/final-menu-artwork')
    args = parser.parse_args()
    dest = ROOT/'.local/ui'/PACK
    install(args.source, dest)
    print(dest)
