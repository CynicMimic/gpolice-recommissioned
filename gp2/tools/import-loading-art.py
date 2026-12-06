#!/usr/bin/env python3
"""Install the five approved loading-screen masters in the owner's private UI cache."""
import argparse
import hashlib
from io import BytesIO
import os
from pathlib import Path
import struct
from tempfile import TemporaryDirectory
from zipfile import ZipFile
import zlib

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
# SHA-256 of the decoded sRGB pixels in the approved lettering revision.
MASTERS = (
    ("rhino",   "62ff99f95ac641d39d88a2e3cb8f23e312ef18db1c8f3984171c548254f05fe4"),
    ("corsair", "df706608d6ae08e316cd228a065b775f32510f64016221a82db2e794e83428c9"),
    ("havoc",   "9b7a204cbfee909247650e4c824e71f007f80857f428365b87ed8873c53848ca"),
    ("raptor",  "eef9610f833aa812f95bd3159f9669f89e0476427c7021f7e30194e0b95d2e53"),
    ("venom",   "b63fe4cd94dc2fc442fc14e8cb91db03a363577dfd132c431f34be1d4269c61c"),
)
MEMBERS = [f"res{i}-{name}-2560x2816.png" for i, (name, _) in enumerate(MASTERS, 12)]
IDENTITY = hashlib.sha256(b"".join(bytes.fromhex(digest) for _, digest in MASTERS)).hexdigest()[:16]
DEST = ROOT / ".local" / "ui" / f"loading-v1-{IDENTITY}"


def write_picture(source, destination, identifier):
    with Image.open(source) as image:
        if image.format != 'PNG' or image.mode != 'RGB' or image.size != (2560, 2816):
            raise ValueError(f"Invalid format or dimensions for picture {identifier}")
        if hashlib.sha256(image.tobytes()).hexdigest() != MASTERS[identifier-12][1]:
            raise ValueError(f"Picture {identifier} differs from the approved lettering revision")
        # Fixed sizes give both architectures the same seek offsets. The largest
        # plane is the exact master. Each smaller level is filtered directly from it.
        with destination.open("wb") as packed:
            packed.write(struct.pack("<8sI", b"WOJLOAD1", identifier))
            for level in range(7):
                size = (40 << level, 44 << level)
                plane = image if size == image.size else image.resize(size, Image.Resampling.LANCZOS)
                pixels = plane.tobytes()
                packed.write(struct.pack("<I", zlib.crc32(pixels)))
                packed.write(pixels)


def install(source):
    DEST.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=DEST.parent, prefix=".loading-") as temporary:
        stage = Path(temporary)
        if source.is_dir():
            for i, name in enumerate(MEMBERS, 12):
                write_picture(source / name, stage / f"{i}.bin", i)
        else:
            with ZipFile(source) as archive:
                if sorted(archive.namelist()) != sorted(MEMBERS):
                    raise ValueError("Expected the five named final masters in the ZIP")
                for i, name in enumerate(MEMBERS, 12):
                    write_picture(BytesIO(archive.read(name)), stage / f"{i}.bin", i)
        # New installs publish all five together. Repairs atomically replace each
        # entry with the same approved content; readers never see partial files.
        if not DEST.exists():
            try:
                os.rename(stage, DEST)
                return
            except OSError:
                if not DEST.is_dir():
                    raise
        for i in range(12, 17):
            (stage / f"{i}.bin").replace(DEST / f"{i}.bin")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="approved lettering-revision ZIP or its extracted directory")
    args = parser.parse_args()
    install(args.source)
    print(DEST)
