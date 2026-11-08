#!/usr/bin/env python3
"""Embed the pinned official SMAA shader in a C string without runtime I/O."""
import argparse
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "third_party/smaa/SMAA.hlsl"
TARGET = ROOT / "src/render/native_smaa_shader.inc"


def generated() -> str:
    # The two high bytes occur in comments. ASCII substitution leaves shader
    # code unchanged and makes this C include portable across source encodings.
    source = SOURCE.read_bytes().decode("latin1").replace("\r\n", "\n")
    source = source.encode("ascii", "replace").decode("ascii")
    lines = ["/* Embedded from third_party/smaa/SMAA.hlsl (MIT). */",
             "static const char gp_smaa_shader_source[] ="]
    lines += ["    " + json.dumps(line) + "\n" for line in source.splitlines(keepends=True)]
    lines.append("    ;\n")
    return "\n".join(lines)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    output = generated()
    if args.check:
        if TARGET.read_text() != output:
            raise SystemExit("Embedded SMAA shader differs from pinned source")
    else:
        TARGET.write_text(output)
