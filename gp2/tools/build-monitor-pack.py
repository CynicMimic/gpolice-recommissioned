"""Build the lossless GP1-format monitor package from the documented GP2 master."""
import hashlib
from pathlib import Path
import struct
import sys
import zlib

from PIL import Image

source, destination = map(Path, sys.argv[1:])
if hashlib.sha256(source.read_bytes()).hexdigest() != "f46b10508c0c6ba9a2e517ad906ad50129a5484893ac67aa9194f2f64c2c5a79":
    raise SystemExit("Dispatch console master differs from the approved PNG")
with Image.open(source) as image:
    if image.size != (5546, 2382) or image.mode != "RGB":
        raise SystemExit("Expected a 5546 x 2382 RGB monitor master")
    pixels = image.tobytes()
header = struct.pack("<8sIII", b"GPCRT01", 5546, 2382, zlib.crc32(pixels))
temp = destination.with_suffix(".tmp")
with temp.open("wb") as output:
    output.write(header)
    output.write(pixels)
temp.replace(destination)
