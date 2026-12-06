"""Build PAL title-specific native MIPS instruction bodies into the console runtime."""

import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from pal_disc import BOOT_NAME, BOOT_SIZE, BOOT_HASH, DEFAULT_CUE, checked_member, data_track, root_files

# byte offsets within the identified file, guest addresses, and number of 32-bit words.
# The boot file contains a PS-X EXE header. GAMEGYRO is a raw overlay loaded at 80108c90.
REGIONS = (
    (BOOT_NAME, BOOT_SIZE, BOOT_HASH,
     0x800 + 0x10468, 0x80020468, (0x2053c - 0x20468) // 4),
    ("GAMEGYRO.BIN", 59280, "14b59e6143e1608793e6adc17fafee500250a5a4acf5094c6bce42e7cc142988",
     0x6fac, 0x80108c90 + 0x6fac, (0x725c - 0x6fac) // 4),
)
CPU_SHA = "96218958042c80346de19b8151b28a43965bfbebe3cc6fcf7d6a065eb2e216fd"
FRONTEND_SHA = "8f95949797792c89e740b70b46b829ee3fadf9f7f387006ce5b44fff32535b9a"


def read_members(cue):
    with data_track(cue).open("rb") as image:
        files = root_files(image)
        for name, size, digest, offset, pc, count in REGIONS:
            yield name, checked_member(image, files, name, size, digest), pc, offset, count


def verified_text(path, expected_hash):
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != expected_hash:
        raise ValueError(f"Unexpected core revision at {path}")
    return data.decode("utf-8")


def write_if_changed(path, data):
    data = data.encode("utf-8")
    if not path.exists() or path.read_bytes() != data:
        path.write_bytes(data)


def translate(cpu, programs):
    # Keep one source of truth for R3000A hazards, I/O side effects and exceptions.
    # Each emitted case specializes the upstream operation body to a constant opcode.
    pattern = r"^    BEGIN_OPF\((\w+), (0x[\dA-Fa-f]+|0), (0x[\dA-Fa-f]+|0)\);(.*?)^    END_OPF;"
    bodies = {}
    for name, op, fn, body in re.findall(pattern, cpu, re.S | re.M):
        if name not in ("ILL", "INTERRUPT"):
            bodies[(int(op, 0), int(fn, 0))] = body
    code = ["// Generated locally from the hash-checked retail disc.\n"]
    for region, (pc, words) in enumerate(programs):
        code.append(f"if (!IPCache && PC >= 0x{pc:08x}u && PC < 0x{pc + 4 * len(words):08x}u) {{")
        code.append("  switch (PC) {")
        for index, word in enumerate(words):
            opcode = word >> 26
            function = 0 if opcode else word & 63
            body = bodies.get((opcode, function))
            if body is None:
                raise ValueError(f"Unsupported opcode at guest PC {pc + index * 4:#010x}")
            code.extend((f"    case 0x{pc + index * 4:08x}u:",
                         f"      if (instr != 0x{word:08x}u) break;",
                         "      {", f"        const uint32 instr = 0x{word:08x}u;",
                         f"        ++woj_native_count[{region}];", body, "        goto OpDone;", "      }"))
        code.extend(("  }", "}"))
    return "\n".join(code) + "\n"


def build(cue, jobs):
    src = HERE.parent / ".local/deps/beetle-pristine"
    build_dir = HERE / "build"
    core = build_dir / "beetle"
    cpu_path = Path("mednafen/psx/cpu.cpp")
    cpu = verified_text(src / cpu_path, CPU_SHA)
    frontend = verified_text(src / "libretro.cpp", FRONTEND_SHA)
    programs = [(pc, struct.unpack_from(f"<{count}I", data, offset))
                for _, data, pc, offset, count in read_members(cue)]

    if not core.exists():
        build_dir.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=build_dir) as temp:
            staged = Path(temp) / "source"
            shutil.copytree(src, staged, symlinks=True)
            staged.rename(core)
    counter = """static uint64_t woj_native_count[2];
extern "C" uint64_t retro_woj_native_count(unsigned region)
{
    return region < 2 ? woj_native_count[region] : 0;
}
extern "C" void woj_reset_native_counts(void)
{
    woj_native_count[0] = woj_native_count[1] = 0;
}
"""
    cpu = cpu.replace("template<bool DebugMode>\nint32_t PS_CPU::RunReal",
                      counter + "\ntemplate<bool DebugMode>\nint32_t PS_CPU::RunReal")
    # Insertion follows cache fetch and interrupt/timing preparation. Failed guards
    # fall through to the unchanged CPU. Taken branches retain the regular delay slot.
    cpu = cpu.replace("   CGBEGIN\n", "   " + translate(cpu, programs) + "\n   CGBEGIN\n", 1)
    frontend = frontend.replace("void retro_init(void)\n{", """
extern "C" uint64_t retro_woj_native_count(unsigned);
extern "C" void woj_reset_native_counts(void);

void retro_init(void)
{
   woj_reset_native_counts();""")
    frontend = frontend.replace("void retro_unload_game(void)\n{", """void retro_unload_game(void)
{
   const char *stats = getenv("WOJ_NATIVE_STATS");
   if (stats && strcmp(stats, "1") == 0)
      fprintf(stderr, "WOJ native instructions: transform=%llu gyro=%llu\\n",
              (unsigned long long)retro_woj_native_count(0),
              (unsigned long long)retro_woj_native_count(1));""")
    write_if_changed(core / cpu_path, cpu)
    write_if_changed(core / "libretro.cpp", frontend)
    subprocess.run(["make", f"-j{jobs}", "platform=unix",
                    "mednafen_psx_libretro.so"], cwd=core, check=True,
                   env={**os.environ, "CXXFLAGS": "-std=gnu++11"})
    output = build_dir / "woj_pal_libretro.so"
    # Never truncate a shared library a running game may have mapped.
    with tempfile.NamedTemporaryFile(dir=build_dir, delete=False) as temp:
        staged = Path(temp.name)
    try:
        shutil.copy2(core / "mednafen_psx_libretro.so", staged)
        staged.replace(output)
    finally:
        staged.unlink(missing_ok=True)
    print(f"Built {output} with {sum(len(words) for _, words in programs)} native instruction sites")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cue", type=Path, nargs="?", default=Path(os.environ.get("WOJ_CUE") or DEFAULT_CUE))
    parser.add_argument("-j", "--jobs", type=int, default=4)
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("jobs must be a positive integer")
    try:
        build(args.cue, args.jobs)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"Weapons of Justice core build failed: {error}\n")
