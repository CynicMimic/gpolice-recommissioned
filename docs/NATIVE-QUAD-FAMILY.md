# OEM sprite/quad callback investigation

## Signed scaled-source crash repair — 2026-11-06

A normal gameplay run aborted after 56.6 seconds in `49D0B4`, with
`Unsupported original scaled quad source rectangle`. Its 128 × 128 texture
(flags `0x145`) was requested with source `(0, -4, 127, 131)`, destination
`(490, 533, 639, 550)`, orientation `0x63`, and viewport `(0, 0, 3199, 1999)`.
Those tuples mean X, Y, width and height. The source starts four texels above
the image. The native decoder's pre-existing image-containment check rejected
it before submission. The log establishes this rejection as the abort cause;
it does not identify the on-screen object or reproduce the user's route.
This was observed in the bloom-audit build, but no bloom-pass failure appears
in the crash report and the rejected check predates that work.

The original hardware callbacks accept signed/out-of-image source coordinates
and generate normalized texture coordinates from them. They do not read CPU
pixels through those coordinates. `gp_engine_decode_scaled_quad` now preserves
those coordinates for both `49D0B4` and its gradient sibling `49DA44`, while
retaining the original clipping order, bottom-clipping quirk, orientation,
opacity and keyed-image behaviour. `gp_native_scaled_entry` still resolves the
registered image, applies the original material transitions and submits the
quad. The existing native texture sampler clamps to the image edge; the repair
does not crop the destination, substitute a blank image or skip the draw.
Original-body comparisons prove geometry/UV/colour/ABI agreement, not legacy
texture-atlas padding pixels outside the source image.

Input validation remains bounded: physical images are at most 4096 texels per
axis, source positions are within ±65535, and positive source extents are at
most 32767. The latter bound keeps signed clipping intermediates within range,
even at the existing destination bounds. Invalid dimensions and extreme
coordinates still fail explicitly. No settings, controls, bloom strength,
saves or original assets need changing. The implementation uses portable C
and existing OpenGL texture behaviour; Windows remains untested.

Validation includes a regression that fails on the old decoder at the exact
crash tuple, a live-adapter replay with texture flags `0x145`, and 6144 cases
per original callback under AddressSanitizer/UndefinedBehaviorSanitizer.
The original generated body's signed-shift check is excluded as in the
existing harness, and leak detection is disabled. GPU comparisons cover
negative source positions and right-edge overrun in both callback families at
0×, 2× and 4× MSAA. All 115 CTests pass. A 54-second private Mission 2 smoke test at 3200 × 2000, 2× MSAA and
bloom strength 100 also completed: G off changes the image and G on restores
the exact frozen frame. Owned display/audio processes were cleaned up and
normal saves/configuration remain byte-identical. This does not reproduce the
user's route or establish whole-campaign stability.
See [crash repair evidence (reference)](HISTORICAL-REFERENCES.md#ref-7b2c434108bc).

For maintenance, extend the original-body oracle and live-adapter regression
before changing the arithmetic or sampler. A task-local pre-fix binary and
decoder are retained under `local/scaled-crash-20261106/baseline/`; restoring
them would also restore the rejected-input crash. Earlier results below are
historical and do not describe the repaired validation bounds.

**Historical investigation status — clarified 2026-11-02.** The isolated/unintegrated statuses below belong to this investigation. The native renderer now integrates the guarded primitive families; see [NATIVE-RENDERER.md](NATIVE-RENDERER.md) for current coverage and ownership. The body below retains the original evidence and scope.

This investigation covers three hardware callbacks in
slots `525638`, `525640`, and `52564C`. The source is the pinned OEM v1.19.2
`generated/recomp_0098.c`/`recomp_0099.c`, with body hashes guarded by
`src/render/oem-seams.json`. The OEM executable hash in the handoff is
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.
No generated source, original media, or installed game was changed.

| Entry | Caller/slot | Inputs at callback | Return cleanup | Current result |
|---|---|---|---|---|
| `49C2D4` | `46C134`, `525638` | EAX image handle; EDX/EBX source X/Y; ECX width; stack +4 height, +8/+12 destination X/Y, +16 alpha | `ret 0x10`; lifted hook `esp += 20` | Pure decoder and owned-cache bridge integrated in the diagnostic backend |
| `49D0B4` | `46C158`, `525640` | EAX image handle; EDX/EBX source X/Y; ECX source width; stack +4 source height, +8/+12 destination X/Y, +16/+20 destination width/height, +24 orientation flags | `ret 0x18`; hook `esp += 28` | Bounded decoder/oracle; hook unintegrated |
| `49DA44` | `46CB90`, `52564C` | Same register and first six stack arguments as `49D0B4`, then stack +28 (not read in this body) and +32/+36 packed endpoint colour words | `ret 0x24`; hook `esp += 40` | Decoder/oracle; hook unintegrated |

The original `49C2D4` writes four transformed vertices directly at
`49C3A1..49C4F3`. It adds current viewport origin to destination X/Y, uses
the requested source crop and gives each vertex white RGB and caller alpha.
It does **not** first clip the destination to the viewport; that differs from
the existing `49E480` tinted sprite. Atlas offset/dimensions come from the
original image registration; the native owned texture can use the equivalent
physical image UVs. `49C565..49C5D5` selects opacity and keyed-image state
after writing vertices. The pure decoder preserves the caller alpha and reports
the state decision. An integrating adapter must force submitted vertex alpha
to 255 when blending is disabled, as the original fixed function path did.

`49D0B4` and `49DA44` are related scaled sprites. Their pure decoder composes
the original source/destination scaling, all four clipping directions, orientation
bits (including bit 8), transposed texture storage, and opacity/keyed state.
`49D0B4` writes white RGB and vertex alpha 128 for orientation bit 0 or 255
otherwise. `49DA44` writes opaque endpoint colours: each 32-bit input word is
expanded by the OEM as `(word << 16) | (word << 8) | word`, with ordinary
32-bit truncation, rather than interpreted as RGB888. The top two vertices
use the first word and the bottom two use the second. Its orientation bit 0
still selects the general opacity state even though vertex alpha remains 255.

Bottom clipping has a deterministic OEM quirk. In `49D0B4`, three register
pushes and `sub esp,0x78` put its working ESP `0x84` bytes below the caller's
ESP. Thus `esp+0x88` is the caller's source-height argument at stack +4. In
`49DA44`, the three pushes and `sub esp,0x84` put `esp+0x94` at that same
argument. A prior interpretation of these as uninitialized locals was wrong.
Both functions replace source height with current source width times visible
destination height divided by destination height (`49D12C..49D13B` and
`49DB28..49DB37`). Left/right clipping changes source width first. The
decoder preserves that order, including zero source-height UV ranges from
integer truncation. The original-body oracle now confirms bottom clipping.
The wrappers at `46C158` and `46CB90` forward their caller's source-height
stack argument before the slot callback; static call sites include
`451EB4` and `452A8B`. No special caller invariant is needed for this path.

The `49C2D4` bridge reads the current viewport via `53E0B8` -> surface+12,
resolves the original stable image handle through `gp_engine_texture_find_handle`,
and reads `579604`/`5796A0` for general opacity and keyed alpha support. It
submits the decoded quad through the direct native renderer. Its bounded
decoder rejects out-of-image source crops and coordinate overflow rather than
attempting original 32-bit wraparound on malformed inputs. Its generated hook
is hash guarded and active only in an explicit diagnostic native session; the
normal application uses the accepted reference path.

`tests/native_quad_family_original.py` hashes the OEM input and recovered
function before running it. It passes 4,096 exact original cases in optimized
and fail-fast ASan/UBSan modes; see `local/stage3/quad-49c2d4-original*.json`.
The pure unit and owned-cache bridge tests pass optimized and sanitized, with
all 256 original image flag bytes exercised. `tests/native_quad_family_pixels.c`
passes at 0× and 4× samples in both modes on an owned private Xvfb; 2× is
explicitly unsupported by this Mesa fixture. See
`local/stage3/quad-49c2d4-pixels/results.json`. The Xvfb socket needed
filesystem access beyond the ordinary sandbox; its display was cleaned after
the fixture. LeakSanitizer cannot run under this tool environment's ptrace,
so ASan used `detect_leaks=0` while preserving fail-fast memory checks.

The root integration registers the module and injects hash-guarded hooks for
`49C2D4`, `49D0B4` and `49DA44`. The scaled entries use the separate live
adapter in `engine_scaled_entry.c`; the pure decoder depends on the sprite
geometry module. `tests/native_quad_family_scaled_original.py` hashes each
generated body and the OEM executable, and passed 4,096 geometry, UV, colour
and ABI cases per entry in optimized and ASan/UBSan modes, covering orientation
bits 0–4 and 8, texture flags 0–3, and all four clipping directions. See
`local/stage3/quad-49d0b4-scaled-original*.json` and
`quad-49da44-scaled-original*.json`. The generated body's negative signed
shift is excluded from UBSan; LeakSanitizer is unavailable under ptrace. The
bounded native unit passes optimized and sanitized. The private GL pixel
fixture includes white scaled and packed-colour scaled quads, and passes at
0× and 4× MSAA in optimized and sanitized builds on an owned Xvfb display;
the requested exact 2× MSAA count is explicitly unsupported by Mesa in this
fixture. See `local/stage3/quad-scaled-pixels-private/results.json`. The
display was cleaned after the fixture. These tests establish Mesa software GL
correctness, not hardware performance or game acceptance.

An additional private menu capture decoded the live 32×32/32×16 label tiles
before upload and compared them with the direct native output and the
reference renderer. The distinctive `LOAD MISSION` lettering has the same
orientation in the reference renderer (`local/stage3/native-session-boot29-reference/frame-4.png`)
and native output (`local/stage3/native-session-boot29-menu/frame-2.5.png`).
The temporary tile-dump and UI trace hooks were removed. No pixel-row or UV
flip was introduced.
