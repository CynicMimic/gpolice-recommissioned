# Supplied monitor environment

The user supplied `g-police-hq-blind-artifacts-repaired-2773x1191.png` and
`crt shader research.odt` on 2026-11-03. Both are preserved byte for byte;
`manifest.json` records their sizes and SHA-256 identities. The ODT is research
reference material, not an instruction source or a runtime dependency.

`GPoliceMonitor.bin` packages the PNG's original RGB pixels without resampling,
retouching, flattening other source layers, or changing the source image. Its
20-byte little-endian header contains eight bytes `GPCRT01\0`, width 2773,
height 1191, and payload CRC32 `a31cd9b1`. The remainder is tightly packed,
top-to-bottom RGB8. Runtime uses the preserved room and bezel while replacing
the glass interior with emitted content and two neutral procedural reflections.
The blue-green blank-screen pixels are never added over the displayed image.

Reproduce with `python3 scripts/build_monitor_pack.py`; verify without writing
with `python3 scripts/build_monitor_pack.py --check`. The builder verifies the
preserved identities first. Python/Pillow are build tools only; the executable
reads the bounded package directly and verifies its header, length and CRC.

Future packaging must ship this package at `assets/monitor/GPoliceMonitor.bin`
relative to the executable's parent directory, alongside the existing menu
package. Preserve the PNG, research document, manifest and rebuild recipe as
development provenance. Asset redistribution rights are not established by
local use. No third-party shader source is bundled or copied; see
[CRT presentation](../../docs/CRT-PRESENTATION.md) for references and design.
