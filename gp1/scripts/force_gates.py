"""Bind only the OEM's force-output tests to the host. Never enable WinMM joystick polling."""
from collections import Counter
from pathlib import Path
import re
import sys

# (device present, feedback enabled) in PC OEM 1.19.2. Both the native
# callbacks and the numbered routines can contain copies of the same block.
PAIRS = """
417E7D 417E86  43F940 43F965  441349 441352  44198C 44199B  441A41 441A4A
4421EF 4421F8  446103 446110  446771 44677A  447041 44704B  4471E9 4471F3
4472E9 4472F9  4474EB 4474F8  44758E 447597  4476F7 447700  4482F4 4482FD
448377 448394  44845F 44846E  449969 449972  449A56 449A5F  44A2C4 44A2D4
44A4D8 44A4E4  44A532 44A53B  44A571 44A581  456F34 456F3D  45EAFA 45EB07
45EC90 45EC99  45EF28 45EF35  45F0F1 45F0FF  45F286 45F28F  465D7B 465D84
4689BF 4689CE
""".split()
# The original random direction uses rand(). Keep the same sequence formula
# on a private stream so a stick cannot perturb mission or demo randomness.
RANDOM = {"4842EF", "484398", "484562", "4845CF"}
SITES = {pc: "MEM32(0x53DA7C)" if i % 2 else "MEM32(0x53DA78)" for i, pc in enumerate(PAIRS)}
SITES.update(dict.fromkeys(RANDOM, "RECOMP_CALL(sub_004A9F80)"))
MARK = re.compile(r"/\* 0x00(" + "|".join(SITES) + r"): ")


def patch(source, seen):
    lines = source.splitlines(keepends=True)
    for index, line in enumerate(lines):
        site = MARK.search(line)
        if not site:
            continue
        pc = site[1]
        old = SITES[pc]
        if ": cmp " in line:  # The operand snapshot follows the CMP comment.
            index += 1
        if lines[index].count(old) != 1:
            raise ValueError(f"unexpected force operand at {pc}")
        new = "eax = gp_force_random()" if pc in RANDOM else "gp_force_active()"
        lines[index] = lines[index].replace(old, new)
        seen[pc] += 1
    return '#include "../src/force_feedback.h"\n' + "".join(lines)


def main(output, paths):
    output.mkdir(parents=True, exist_ok=True)
    seen = Counter()
    copies = {p.name: patch(p.read_text(), seen) for p in paths}
    if missing := SITES.keys() - seen:
        raise ValueError(f"missing OEM force sites: {sorted(missing)}")
    # The pinned translation includes multiple entry points for some routines.
    # A lost copy would leave just that entry point with silent weapon effects.
    counts = sum(seen[p] for p in PAIRS), sum(seen[p] for p in RANDOM)
    if counts != (616, 37) or any(seen[a] != seen[b] for a, b in zip(PAIRS[::2], PAIRS[1::2])):
        raise ValueError(f"unexpected OEM force site counts {counts}, check translation unit list")
    for name, data in copies.items():
        target = output / name
        if not target.exists() or target.read_text() != data:
            target.write_text(data)


if __name__ == "__main__":
    main(Path(sys.argv[1]), map(Path, sys.argv[2:]))
