#!/usr/bin/env python3
"""Install the supplied blue GP loading emblem in the private UI cache."""
import argparse
import hashlib
from pathlib import Path
import shutil
import struct
from tempfile import TemporaryDirectory
import zlib

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
PACK = 'loading-emblem-v1'
MASTER_SHA256 = 'a1c588020175e406cd288bb74d1ab80e4737c5b2c66dba2977625b7d21ae1464'
DEST = ROOT / '.local/ui' / PACK


def install(source, destination=DEST):
    if hashlib.sha256(source.read_bytes()).hexdigest() != MASTER_SHA256:
        raise ValueError('Expected the approved 4 December 2026 loading emblem PNG')
    with Image.open(source) as image:
        if image.mode != 'RGBA' or image.size != (1774, 887):
            raise ValueError('Unexpected loading emblem format or dimensions')
        # Loading always clears to black. Composite alpha before filtering so
        # hidden RGB in transparent pixels cannot introduce coloured fringes.
        rgb = Image.new('RGB', image.size)
        rgb.paste(image, mask=image.getchannel('A'))
    destination.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=destination.parent, prefix='.emblem-') as tmp:
        stage = Path(tmp)
        shutil.copyfile(source, stage / 'master.png')
        with (stage / '7.bin').open('wb') as packed:
            packed.write(struct.pack('<8sI', b'WOJEMBL1', 7))
            for level in range(7):
                plane = rgb.resize((28 << level, 14 << level), Image.Resampling.LANCZOS)
                pixels = plane.tobytes()
                packed.write(struct.pack('<I', zlib.crc32(pixels)))
                packed.write(pixels)
        destination.mkdir(exist_ok=True)
        # Atomic file replacement also permits reinstalling from master.png.
        for name in ('master.png', '7.bin'):
            (stage / name).replace(destination / name)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path, nargs='?', default=DEST / 'master.png')
    args = parser.parse_args()
    install(args.source)
    print(DEST)
