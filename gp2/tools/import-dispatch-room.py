#!/usr/bin/env python3
"""Import the approved GP2 desk-reflection loop for the native CRT compositor."""
import argparse
import hashlib
from pathlib import Path
import struct
import subprocess
from tempfile import NamedTemporaryFile
import zlib

import numpy as np
from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
VIDEO = ROOT / "assets/monitor/dispatch-crt-loop.mp4"
MASTER = ROOT / "docs/images/dispatch-console-deck-final.png"
OUTPUT = ROOT / ".local/ui/dispatch-room-v1/motion.bin"
WIDTH, HEIGHT, RATE, FRAMES = 1280, 550, 24, 384


def moving_regions(video):
    # At quarter scale, range over the entire loop separates the lamps and
    # instruments from encoder noise on the stationary desk and metalwork.
    size = (WIDTH // 4, (HEIGHT + 2) // 4)
    data = subprocess.check_output(["ffmpeg", "-v", "error", "-i", str(video), "-an",
        "-vf", f"scale={size[0]}:{size[1]}:flags=area,format=rgb24", "-fps_mode", "passthrough",
        "-f", "rawvideo", "-threads", "1", "pipe:1"])
    pictures = np.frombuffer(data, np.uint8).reshape(FRAMES, size[1], size[0], 3)
    motion = np.ptp(pictures, axis=0).max(axis=2)
    # The authored room has two side racks, four pilot lamps above the main
    # CRT and one power LED below it. Exclude compression shimmer on the fixed
    # keyboard and centre bezel before feathering the moving regions.
    y, x = np.ogrid[:size[1], :size[0]]
    x = (x + .5) * 1386 / size[0]
    y = (y + .5) * 596 / size[1]
    emitters = ((x < 367) | (x > 1022) |
                ((x > 550) & (x < 850) & (y < 70)) |
                ((x > 871) & (x < 895) & (y > 510) & (y < 550)))
    mask = Image.fromarray(np.uint8((motion >= 4) & emitters) * 255)
    mask = mask.filter(ImageFilter.MaxFilter(7)).filter(ImageFilter.GaussianBlur(1.25))
    return np.asarray(mask.resize((WIDTH, HEIGHT), Image.Resampling.BILINEAR), np.float32)[:, :, None] / 255


def build(video, output):
    for path, digest in ((video, "478a000115a1aa8493d278fb16712e004a95bbc568456aabf23ae18fe1af1fe2"),
                         (MASTER, "f46b10508c0c6ba9a2e517ad906ad50129a5484893ac67aa9194f2f64c2c5a79")):
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f"Artwork differs from the approved master: {path}")
    with Image.open(MASTER) as image:
        base = np.asarray(image.convert("RGB").resize((WIDTH, HEIGHT), Image.Resampling.LANCZOS), dtype=np.int16)
    command = ["ffmpeg", "-v", "error", "-i", str(video), "-map", "0:v:0", "-an",
               "-vf", f"scale={WIDTH}:{HEIGHT}:flags=lanczos,format=rgb24", "-fps_mode", "passthrough",
               "-f", "rawvideo", "-threads", "1", "pipe:1"]
    weights = moving_regions(video)
    header = struct.pack("<8s4I", b"WOJROOM1", WIDTH, HEIGHT, RATE, FRAMES)
    output.parent.mkdir(parents=True, exist_ok=True)
    tmp = None
    try:
        with NamedTemporaryFile(dir=output.parent, delete=False) as packed:
            tmp = Path(packed.name)
            packed.write(header + bytes(4 * FRAMES))
            lengths = []
            with subprocess.Popen(command, stdout=subprocess.PIPE) as decoder:
                for _ in range(FRAMES):
                    raw = decoder.stdout.read(WIDTH * HEIGHT * 3)
                    if len(raw) != WIDTH * HEIGHT * 3:
                        raise ValueError("Truncated dispatch animation")
                    delta = np.frombuffer(raw, dtype=np.uint8).reshape(base.shape) - base
                    # Preserve full-resolution room detail. Reject small codec
                    # variations in unchanged colour channels and store signed
                    # corrections in an ordinary linearly filtered RGB8 texture.
                    delta[np.abs(delta) <= 2] = 0
                    pixels = np.clip(128 + np.rint(delta * weights * .5), 0, 255).astype(np.uint8)
                    frame = zlib.compress(pixels.tobytes(), level=5)
                    lengths.append(len(frame))
                    packed.write(frame)
                if decoder.stdout.read(1) or decoder.wait():
                    raise ValueError("Expected exactly 384 decoded pictures")
            packed.seek(len(header))
            packed.write(struct.pack(f"<{FRAMES}I", *lengths))
        tmp.chmod(0o644)
        tmp.replace(output)
    finally:
        if tmp is not None:
            tmp.unlink(missing_ok=True)
    print(f"{output}: {FRAMES} frames, {output.stat().st_size:,} bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--video", type=Path, default=VIDEO)
    parser.add_argument("--output", type=Path, default=OUTPUT)
    args = parser.parse_args()
    build(args.video.resolve(), args.output.resolve())
