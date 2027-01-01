#!/usr/bin/env python3
"""Compare the native Raptor's stride speed with the original instructions, including landings that overflow 32 bits.

Runs GAMERAPT 80111d38 to 80111d94 from the player's own PAL disc in an emulated
CPU. Needs unicorn. Saves nothing.
"""
import argparse
import os
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
SRC = HERE.parent/"native/mission"
sys.path.insert(0, str(SRC))
from disc_assets import MissionDisc, form1_data
from pal_disc import DEFAULT_CUE

BASE, FIRST, LAST, ACTOR = 0x80108c90, 0x80111d38, 0x80111d94, 0x80010000
PROBE = '''#include "vehicle_raptor.hpp"
#include <iostream>
int main() {int a,b,c;while(std::cin>>a>>b>>c)std::cout<<woj::mission::raptor_stride_speed(a,b,c)<<'\\n';}
'''


def cases():
    rng = random.Random(1997)
    # The first row is the Story 22 landing at a run. Compilers disagreed on it.
    yield from ((-20324, 1177, 20), (-16259, 1177, 21), (20324, 1177, 20), (486, 1177, 21), (0, 1177, 20))
    for _ in range(4000):
        yield rng.randrange(-32000, 32001), rng.randrange(0, 1738), rng.randrange(1, 65)


def original(image, rows):
    from unicorn import Uc, UC_ARCH_MIPS, UC_MODE_LITTLE_ENDIAN, UC_MODE_MIPS32
    from unicorn import mips_const as r
    cpu = Uc(UC_ARCH_MIPS, UC_MODE_MIPS32 | UC_MODE_LITTLE_ENDIAN)
    cpu.mem_map(0, 0x200000)
    cpu.mem_write(BASE & 0x1fffff, bytes(image))
    for stride, scale, dt in rows:
        cpu.mem_write((ACTOR & 0x1fffff)+0x1c8, struct.pack("<i", stride))
        cpu.mem_write((ACTOR & 0x1fffff)+0x1ee, struct.pack("<H", scale))
        cpu.reg_write(r.UC_MIPS_REG_S1, ACTOR)
        cpu.reg_write(r.UC_MIPS_REG_S3, dt)
        cpu.emu_start(FIRST, LAST, count=100)
        # Unicorn leaves the counter on the last instruction it ran, or just after it.
        if cpu.reg_read(r.UC_MIPS_REG_PC) & 0xffffffff not in (LAST-4, LAST):
            raise ValueError(f"The original stride calculation stopped at {cpu.reg_read(r.UC_MIPS_REG_PC) & 0xffffffff:08x}")
        yield struct.unpack("<i", struct.pack("<I", cpu.reg_read(r.UC_MIPS_REG_S2) & 0xffffffff))[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cue", type=Path, default=DEFAULT_CUE)
    args = parser.parse_args()
    rows = list(cases())
    disc = MissionDisc(args.cue)
    with disc.track.open("rb") as stream:
        image = form1_data(stream, *disc.files["GAMERAPT.BIN"])
    expected = list(original(image, rows))
    with tempfile.TemporaryDirectory(prefix="woj-stride-") as tmp:
        source, probe = Path(tmp)/"probe.cpp", Path(tmp)/"probe"
        source.write_text(PROBE, encoding="utf-8")
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-O2", f"-I{SRC}", source, "-o", probe], check=True)
        text = "".join(f"{a} {b} {c}\n" for a, b, c in rows)
        got = list(map(int, subprocess.run([probe], input=text, text=True, capture_output=True, check=True).stdout.split()))
    for row, want, have in zip(rows, expected, got, strict=True):
        if want != have:
            raise SystemExit(f"Stride, scale and time {row}: the original gives {want}, the port {have}")
    wrapped = sum(abs(a)*256*b > 0x7fffffff for a, b, _ in rows)
    print(f"PASS {len(rows)} stride speeds match the original, {wrapped} of them past 32 bits. "
          f"Story 22 landing: {expected[0]}.")


if __name__ == "__main__":
    main()
