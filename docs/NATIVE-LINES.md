# Native original line families

The six original line callbacks now have direct native implementations. The
native backend receives engine coordinates and colours, prepares its own
vertices, and submits OpenGL lines or the original two-triangle line geometry.
It never reads the old graphics vertex or command buffers. Existing source
generation guards remain owned by `scripts/integrate_native_render.py`.

| Original entry | Input | Native geometry | Original stack cleanup, including return address |
|---|---|---|---:|
| `495020` | Palette index | Two endpoints | 12 bytes |
| `495274` | RGBA | Two endpoints | 20 bytes |
| `495568` | Two RGB colours, shared alpha | Two endpoints | 32 bytes |
| `4958A0` | Palette index | Four vertices, two triangles | 12 bytes |
| `495CA8` | RGBA | Four vertices, two triangles | 20 bytes |
| `4960BC` | Two RGB colours, shared alpha | Four vertices, two triangles | 32 bytes |

`src/render/engine_lines.c` owns the two RGBA entries.
`src/render/engine_line_variants.c` owns the two indexed and two gradient
entries. Its `gp_native_line_variant_entry(entry, eax, edx, ebx, ecx, esp)`
returns false while the native engine is inactive. The generated entry retains
the original implementation in that case. While active, invalid data aborts
with a clear diagnostic; it cannot silently fall through to a legacy renderer.
The caller performs the original cleanup shown above only after success.

All six use the original viewport's 16-bit offset addition and signed-16-bit
interpretation. Five entries then clamp both X and Y to the original shared
coordinate limit at `588AFC`. The indexed true-line entry `495020` deliberately
does not perform that clamp. The indexed pair maps coordinates through the
original screen origin and inverted Y; the RGB/gradient entries already use
screen coordinates. The native entry adapter reads the current original center
at `5429D0/5429D4`, rather than assuming the active frame's saved center is
unchanged. Indexed entries read the original active RGB6 palette at `5419CC`;
palette channels retain the original multiply-by-four conversion.

The four-vertex entries preserve the original endpoint expansion. For each
coordinate, the second copy moves one pixel toward the original center; exact
equality chooses minus one. Their triangles remain `0,1,2` and `0,2,3` and the
gradient pair carries the corresponding endpoint colour to each copied vertex.
This unusual original construction is retained rather than replaced by a new
constant-width line algorithm. Original constants `4FD4EC/4FD4F0/4FD4F4` are all
−1.0 in the pinned OEM executable.

Prepared depth and reciprocal W remain 1. Alpha handling preserves the original
enable flag at `579604`: the pure decoder retains the original vertex alpha and
reports whether blending is selected. The direct UI adapter substitutes opaque
alpha only when original blending is disabled, so the UI backend reproduces that
state. Gradient interpolation is native; the original palette entries are
always opaque. These UI submissions retain ordering and use the backend's UI
depth policy. Full scene integration must still verify callback phase/state
against real menu and gameplay coverage.

## Evidence

`tests/native_render_line_original.py` validates OEM SHA-256
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`
and each original lifted body hash from the renderer manifest. It compiles the
six unchanged original routines into a private fixture and compares them with
the native decoders over **24,576 deterministic cases**. Checks cover coordinates,
depth, reciprocal W, endpoint colours, original blend-state selection, saved
registers and original stack cleanup. The oracle inspects original prepared
vertex output only inside the test; production native code never consumes it.
Unexpected original buffer-flush calls abort the fixture.

`tests/native_render_line_variants.c` exercises signed wrapping, the indexed
unclamped path, all quad branches including center equality, index truncation,
RGB6 validation, gradient continuation, unmapped reads, address overflows,
invalid widths/arguments/colours, unchanged output on failure, inactive
adapters, direct line/triangle submission and disabled-alpha behavior. It
passes with warnings treated as errors and with AddressSanitizer/UBSan.

`tests/native_render_line_pixels.c` runs the four indexed/gradient adapters
through the actual native GL backend. Pixel checks cover interpolated endpoint
colour, alpha 128, disabled alpha with raw alpha zero, palette colour, both
original quad families and untouched background. Optimized and sanitized runs
pass at 0 and 4 samples on an owned private Xvfb Mesa software driver. Exact
2-sample output is explicitly unsupported by that driver, as with the existing
renderer tests. The fixture initializes video only and creates no game, audio
device or user-display window. Its driver cleans up the owned display process.
LeakSanitizer is disabled for the sandbox's traced execution environment.

The source/original-call comparison proves prepared-data equivalence within
the checked domains. Synthetic native pixel tests prove the implemented
backend paths produce the expected output. They do not establish complete
mission coverage, pixel-identical legacy rasterization, hardware performance,
or visual acceptance of the full game.

The portable code uses checked little-endian resource reads and explicit
16-bit wrap semantics. A future Windows build can use these same native
adapters and SDL/OpenGL entry points; none of the prior binary hooks is needed.
