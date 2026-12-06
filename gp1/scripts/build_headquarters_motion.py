#!/usr/bin/env python3
"""Prepare the approved headquarters loop for the native room compositor."""
import hashlib
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

FOLDER = Path(__file__).resolve().parents[1] / "assets/monitor"
VIDEO = FOLDER / "headquarters-crt-loop.mp4"
PLATE = FOLDER / "g-police-hq-blind-artifacts-repaired-2773x1191.png"
WIDTH, HEIGHT, RATE, FRAMES = 1280, 550, 24, 384


def build():
    for path, digest in [(VIDEO, "354460569ac49b277abc51054891740fff72c5e8f398844503c82ceb58f0ebe4"),
                         (PLATE, "3ce09d8d72d390e3caacce727341d308d0cbb92ce090474edb8f22186f270fad")]:
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f"Unexpected artwork: {path}")

    # Coordinates on the artists' 1386 x 596 guide. Include the screens,
    # steady lamps, ceiling and desk spill, plus the central monitor's LED.
    areas = [(55,80,314,172), (1180,78,1385,174),
             (264,190,350,232), (1083,190,1169,233),
             (133,269,356,380), (1095,268,1378,375), (1140,168,1385,286),
             (868,533,900,582)]
    mask = Image.new("L", (1386,596))
    draw = ImageDraw.Draw(mask)
    for area in areas:
        draw.rectangle(area, fill=255)
    mask = mask.filter(ImageFilter.GaussianBlur(3)).resize((WIDTH,HEIGHT), Image.Resampling.BILINEAR)
    weight = np.asarray(mask, np.float32)[:,:,None] / 255
    with Image.open(PLATE) as im:
        base = np.asarray(im.convert("RGB").resize((WIDTH,HEIGHT), Image.Resampling.LANCZOS), np.int16)

    # The compositor draws neutral reflections over the live glass. Measure
    # their brightness from the two reflected ceiling lamps on the movie plate.
    centres = [(round(x*WIDTH/1386), round(114*HEIGHT/596)) for x in (517,876)]
    def lamp_levels(image):
        return [image[y-2:y+3, x-8:x+9, 1].mean() for x,y in centres]
    reference = lamp_levels(base)

    header = struct.pack("<8s4I", b"GPHQANI2", WIDTH, HEIGHT, RATE, FRAMES)
    command = ["ffmpeg", "-nostdin", "-v", "error", "-i", str(VIDEO), "-map", "0:v:0", "-an",
               "-vf", f"scale={WIDTH}:{HEIGHT}:flags=lanczos,format=rgb24", "-fps_mode", "passthrough",
               "-f", "rawvideo", "-threads", "1", "pipe:1"]
    target = FOLDER / "GPoliceMonitor.motion"
    with tempfile.TemporaryDirectory(dir=FOLDER) as staging:
        complete = Path(staging) / target.name
        with complete.open("wb") as tmp:
            tmp.write(header + bytes(4*FRAMES))
            lengths = []
            with subprocess.Popen(command, stdout=subprocess.PIPE) as decoder:
                for _ in range(FRAMES):
                    raw = decoder.stdout.read(base.size)
                    if len(raw) != base.size:
                        raise ValueError("Incomplete headquarters frame")
                    picture = np.frombuffer(raw,np.uint8).reshape(base.shape)
                    # The shader adds reflection intensity in linear light.
                    gains = [round(4096*(level/ref)**2.2) for level,ref in zip(lamp_levels(picture),reference)]
                    delta = picture - base
                    delta[np.abs(delta) <= 2] = 0
                    plane = np.clip(128 + np.rint(delta * weight * .5), 0, 255).astype(np.uint8)
                    packed = zlib.compress(struct.pack("<2H", *gains) + plane.tobytes(), level=6)
                    lengths.append(len(packed))
                    tmp.write(packed)
                if decoder.stdout.read(1) or decoder.wait():
                    raise ValueError("Expected exactly 384 frames")
            tmp.seek(len(header))
            tmp.write(struct.pack(f"<{FRAMES}I", *lengths))
        complete.replace(target)


if __name__ == "__main__":
    build()
