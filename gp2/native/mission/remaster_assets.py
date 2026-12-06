"""Install pre-rendered audio patches using the original PAL sample as a predictor."""
from functools import lru_cache
import hashlib
import json
import math
from pathlib import Path
import struct
from zipfile import ZipFile, BadZipFile

BUNDLE = Path(__file__).resolve().parents[2] / "assets" / "audio"
INDEX = BUNDLE / "index.json"
PATCH = struct.Struct("<4sIi32s32s")
PCM = struct.Struct("<IHHI")
EFFECT = struct.Struct("<4sIi")


def predicted_bytes(source, rate, repeat):
    original_rate, channels, bits, frames = PCM.unpack_from(source)
    if channels != 1 or bits != 16 or frames == 0 or len(source) != PCM.size + frames*2:
        raise ValueError("Invalid PAL mono audio source")
    common = math.gcd(original_rate, rate)
    up, down = rate//common, original_rate//common
    if (up, down) not in ((7,3), (7,6), (4,1), (8,1)) or frames % down:
        raise ValueError("Unexpected PAL sample rate or frame count")
    raw = source[PCM.size:]
    if repeat != -1:
        if not 0 <= repeat < frames or down != 1:
            raise ValueError("Invalid original sound loop")
        raw += raw[repeat*2:]
    # Copy original whole samples into each polyphase lane. The patch contains
    # every difference from these anchors, including all filtering and AI output.
    predicted = bytearray(len(raw)*up//down)
    for phase in range(up):
        offset = (phase*down//up)*2
        for byte in (0, 1):
            predicted[phase*2+byte::2*up] = raw[offset+byte::2*down]
    return predicted


def xor_bytes(a, b):
    if len(a) != len(b):
        raise ValueError("Audio patch has the wrong size")
    return (int.from_bytes(a,"little") ^ int.from_bytes(b,"little")).to_bytes(len(a),"little")


def output_header(source, rate):
    original_rate, _, _, frames = PCM.unpack_from(source)
    return PCM.pack(rate,1,16,frames*rate//original_rate)


def effect_footer(source, repeat):
    return EFFECT.pack(b"SFX3", PCM.unpack_from(source)[0], repeat)


@lru_cache(maxsize=2)
def _index(contents):
    index = json.loads(contents)
    if index.get("format") != 1 or index.get("disc") != "SCES-01625":
        raise ValueError("Unsupported bundled audio index")
    return index["archives"]


@lru_cache(maxsize=256)
def _verify_archive(path, expected, mtime, size):
    checksum = hashlib.sha256()
    with path.open("rb") as stream:
        for part in iter(lambda: stream.read(256*1024), b""):
            checksum.update(part)
    if checksum.hexdigest() != expected:
        raise ValueError(f"Damaged bundled audio archive {path.name}")


def write_pair(path, original, remastered):
    """Store both editions together inside the private import transaction."""
    retail = path.parent / "original"
    retail.mkdir(exist_ok=True)
    (retail / path.name).write_bytes(original)
    path.write_bytes(remastered)


class AudioPack:
    def __init__(self, bundle=BUNDLE):
        self.bundle = bundle
        self.archives = _index((bundle/"index.json").read_bytes())

    def _install(self, source, bank, key, effects):
        # The Debian installer writes an empty archive index for disc-only audio.
        # The native mixer accepts original-rate PCM for both sound settings.
        if not self.archives:
            return source
        name = bank + ".zip"
        path = self.bundle/name
        try:
            stat = path.stat()
            _verify_archive(path,self.archives[name],stat.st_mtime_ns,stat.st_size)
            with ZipFile(path) as archive:
                patch = archive.read(key)
            magic,rate,repeat,original,output = PATCH.unpack_from(patch)
            if magic != b"GPA1" or hashlib.sha256(source).digest() != original:
                raise ValueError("Patch and disc sample disagree")
            if rate != (88200 if effects else 44100) or (not effects and repeat != -1):
                raise ValueError("Unexpected audio patch format")
            base = predicted_bytes(source,rate,repeat)
            lanes = patch[PATCH.size:]
            if len(lanes) != len(base):
                raise ValueError("Truncated audio patch")
            # The low and high bytes compress better in separate lanes.
            delta = bytearray(len(base))
            delta[::2] = lanes[:len(base)//2]
            delta[1::2] = lanes[len(base)//2:]
            result = output_header(source,rate) + xor_bytes(base,delta)
            if effects:
                result += effect_footer(source,repeat)
            if hashlib.sha256(result).digest() != output:
                raise ValueError("Restored audio hash mismatch")
            return result
        except (OSError, KeyError, ValueError, BadZipFile, struct.error) as error:
            raise ValueError(f"Cannot install bundled sound {bank}/{key}. Restore assets/audio from the mod. {error}") from error

    def speech(self, filename, channel, original):
        return self._install(original,Path(filename).stem,f"{channel:02d}",False)

    def effect(self, vag, original):
        return self._install(original,"effects",hashlib.sha256(vag[48:]).hexdigest(),True)
