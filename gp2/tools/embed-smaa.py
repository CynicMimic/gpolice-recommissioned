#!/usr/bin/env python3
"""Embed the pinned official SMAA shader in a C++ string, so the game needs no shader file at run time.

The source is third_party/smaa/SMAA.hlsl (iryoku/smaa commit
71c806a838bdd7d517df19192a20f0c61b3ca29d, MIT), the same pinned copy the first
game's port embeds. Run with --check to confirm native/mission/smaa_shader.inc
still matches it. See docs/GRAPHICS.md.
"""
import argparse
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "third_party/smaa/SMAA.hlsl"
TARGET = ROOT / "native/mission/smaa_shader.inc"


def generated() -> str:
    # The two high bytes occur in comments. ASCII substitution leaves shader
    # code unchanged and keeps the include portable across source encodings.
    source = SOURCE.read_bytes().decode("latin1").replace("\r\n", "\n")
    source = source.encode("ascii", "replace").decode("ascii")
    lines = ["// Embedded from third_party/smaa/SMAA.hlsl (MIT) by tools/embed-smaa.py; do not edit.",
             "static const char smaa_shader_source[] ="]
    lines += ["    " + json.dumps(line) for line in source.splitlines(keepends=True)]
    lines.append("    ;\n")
    return "\n".join(lines)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="fail if the embedded copy differs")
    args = parser.parse_args()
    output = generated()
    if args.check:
        if not TARGET.exists() or TARGET.read_text() != output:
            raise SystemExit("native/mission/smaa_shader.inc differs from third_party/smaa/SMAA.hlsl; run tools/embed-smaa.py")
        print("smaa_shader.inc matches third_party/smaa/SMAA.hlsl")
    else:
        TARGET.write_text(output)
        print(f"wrote {TARGET.relative_to(ROOT)}")
