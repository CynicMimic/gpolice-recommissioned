# Native original sprite storage orientation

The native flagged sprite path now carries original TEX descriptor flags into
the `49C778` source decoder. Descriptor bit 1 (`0x2`) means the stored source
axes are transposed. The physical image remains unchanged in the resource cache
and GPU texture. Source cropping uses the logical dimensions and the original
orientation composition produces the physical UVs directly.

## Observed failure and source evidence

The normal native boot reached an original font sprite with handle `0x51CF10`,
source rectangle `(0,0,15,31)`, destination `(855,85)` and caller flags `1`.
The native cache reported a physical 32×16 image and flags `7`; rejecting a
31-pixel source height against 16 pixels discarded required source metadata.
The fresh read-only snapshot is in
`local/stage3/native-sprite-resource1/run.log`, lines 208–228:

| Original resource | Observed content |
|---|---|
| TEX address | `0x10A5EC28` |
| TEX first four words | `00100020 00070000 00FFFFFF 00000002` |
| PAL handle | `0x51CF0C` |
| BMP handle | `0x51CF08` |
| BMP header bytes | `01 00 20 00 10 00 02 00 13 00 03 00` |
| Native cache | width 32, height 16, flags 7, revision 389 |

Both the original TEX and BMP identify the physical 32×16 dimensions. Flag
`0x2` is already present in the original TEX. This is not evidence of a cache
mutation, a malformed font, or a need to resize an asset. The original
`49C8E3` tests that exact bit, swaps its working width/height at
`49C8E9..49C8F5`, and composes caller orientation at `49C8F9..49C910` and
`49CD61..49CD84`.

| Identity | SHA-256 |
|---|---|
| OEM executable | `7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25` |
| Original lifted `49C778` body before native integration | `6540416fcd13fac033a8ef0f4f85b99f34eb4748adbca186ebb1e84dcb17b7c1` |
| Original lifted `49E9F0` body before native integration | `97cebcb8e41cdcf9b3b249d181947236c7262d223de1d10191ab9a4350cbca2f` |

The original clips negative destination coordinates, then right/bottom, and
returns empty before leasing the image. The native flagged decoder now follows
that order. The observed `(855,85)` call therefore returns empty before source
validation, while an onscreen `(0,0,15,31)` crop validates against logical
16×32 dimensions and draws correctly from the physical 32×16 texture.

## Implementation and interface

`gp_engine_decode_flagged_texture_sprite` in `engine_sprite.c` adds the original
`texture_flags` word ahead of the existing caller flags and opacity-enable
arguments. `gp_native_engine_flagged_sprite` passes `texture.flags` from the
already resolved native resource. The older `gp_engine_decode_flagged_sprite`
interface remains available and means a source with no storage transposition.
No resource loader, pixel decoder, atlas allocator or asset file is changed.

When storage bit 1 is set, the implementation swaps the logical dimensions,
then preserves the original branch precedence:

| Caller turn selection | Storage-orientation composition |
|---|---|
| None of `0x118` | Set `0x8` |
| `0x8` present | XOR `0x18` |
| Otherwise `0x10` present | XOR `0x110` |
| Otherwise `0x100` present | XOR `0x100` |

All these branches also XOR mirror bit `0x4`. The resulting ordinary source
orientation selects the original vertex order and UV axes. Multiple turn bits
retain the original `0x8`, then `0x10`, then `0x100` precedence. Caller bit 0
selects opacity 128 only when original `579604` is nonzero; otherwise opacity
is 255. The remaining color channels are white, preserving texture colors.

Visible source rectangles remain bounded. The decoder rejects invalid images,
unsupported viewport dimensions, negative original source coordinates and
source crops outside the surviving logical image. A missing storage bit does
not permit an oversized source crop. Failure leaves output unchanged. Wide
temporaries avoid signed C overflow for malformed inputs; this safety domain
does not claim equivalence for arbitrary wrapping original coordinates.

## Validation

- `tests/native_sprite_original.py` runs the exact hash-pinned original
  `49C778` in a private arena. It compares 67,584 cases across both storage
  states, all 512 low-nine-bit caller flag combinations, non-square image sizes,
  clipping and opacity-enable choices. Each flag combination also includes the
  actual 15×31 crop offscreen, onscreen, left/top clipped and right/bottom
  clipped. Original/native vertex position, UV, color, depth, reciprocal W,
  stack cleanup, callee-saved registers and resource pin balance match.
  Optimized and ASan/UBSan executions pass; reports are
  `local/stage3/sprite-storage-original.json` and
  `local/stage3/sprite-storage-original-sanitized.json`.
- `tests/native_sprite_storage.c` checks explicit physical UVs, the observed
  crop, viewport origin, both clipping edges, opacity, rejection without the
  storage bit, unchanged output on failure and empty-before-resource-validation.
  Optimized and ASan/UBSan executions pass.
- `tests/native_sprite_storage_pixels.c` uploads an asymmetric physical 32×16
  image and draws logical 15×31 crops through the direct native renderer. An
  independent physical-pixel mapping checks every output pixel for the six
  caller orientation modes, opacity enable/disable, clipping, viewport origin
  and the observed empty boot call. It also verifies the successful gameplay
  presentation phase. Private Mesa GL tests pass at 0 and 4 samples, both
  optimized and ASan/UBSan. Exact 2 samples is explicitly unsupported on this
  test driver. Evidence: `local/native-sprite-storage-pixels/results.json`.

The unit links `tests/native_sprite_storage.c` and `engine_sprite.c` with libm.
The pixel fixture adds `native_render.c` and SDL2. It uses the existing
`tests/native_render_driver.py` private-display runner. No game, original
resource archive, audio subsystem or user display is opened by these fixtures.

The root's subsequent native boot 9 passed this earlier failure and reached the
separate unsupported `49E480` primitive. That is bounded startup evidence;
complete frontend visibility and gameplay are not established by these tests.
The GPU pixel result uses Mesa software GL, not hardware GPU acceptance.

## Scaled sprite and bitmap text boundary

Original `49E9F0`, used by `gp_native_engine_sprite_draw` and native bitmap/FPS
text, has different source semantics. Inspection of its complete original body
finds **no TEX bit-1 test, dimension swap or caller turn/mirror composition**.
It selects the 72-byte original image registration record at `5429E0` using
the descriptor index at `49EABD`, selects its backing atlas at `49EAD8`, and
forms UVs directly from physical source coordinates:

- `49EB9B..49EBA5`: source X plus registration offset `+0x24`, divided by atlas
  width `+0x10`.
- `49EBA8..49EBAF`: source Y plus registration offset `+0x28`, divided by atlas
  height `+0x14`.
- Its only TEX flag test is bit 0 at `49ED81`; this is separate transparency
  state, not storage orientation.

The native cache owns each physical image separately, so the same physical
source axes use its own width/height with no original atlas offset. Applying
the new flagged-sprite transposition to this scaled route would change the
original primitive's semantics. No scaled-route implementation was changed.
The bitmap helper continues to provide its original physical glyph atlas
coordinates. This conclusion is source-backed; this task did not add an
exhaustive scaled-function clipping/ABI oracle or claim new live bitmap/FPS
acceptance. Future scaled-path failures should be reproduced against
`49E9F0` independently rather than importing `49C778`'s orientation policy.

## Future Windows portability

Storage flags, clipping and orientation belong to the portable source-geometry
decoder. The implementation uses fixed-width metadata and native image UVs;
it depends on no Linux-specific resource conversion. The same original oracle
and asymmetric texture fixture should be reused for a future Windows backend.
Windows launch, driver sampling and presentation remain untested.
