# Native tinted sprite submission

Original callback `0x49E480` now submits its unscaled, tinted sprite directly to
the native GPU renderer. The implementation reads original engine coordinates,
viewport, colours and material state, then uses the existing owned native image
cache. It does not construct DirectDraw/D3D objects, execute a graphics wrapper,
copy a rendered frame, transpose the asset, or repack the original atlas.

## Source identity and observed boundary

The exact original routine is retained in `generated/recomp_0099.c` as
`sub_0049E480`. The oracle removes only the generated native entry hook and
checks its complete original body against `src/render/oem-seams.json`.

| Identity | SHA-256 |
|---|---|
| OEM executable | `7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25` |
| Original lifted `49E480` body | `23f73f71cf62d9880e81c0a9f1580155e188635678710c4a26873c1f64d89b18` |

Native boot 9 stopped explicitly at this unsupported callback, following
`46C184`, with image handle `0x51CEBC`, source `(0,0)` and width 31. Evidence is
`local/stage3/native-session-boot9/run.log`. The subsequent implementation is
based on the complete routine, rather than assuming that this one observed
argument set describes every call.

The original hardware frontend installer `493E5D/493E83` selects this routine
through callback slot `525644`. Wrapper `46C184` converts its caller flag bit 0
to alpha 128 or 255 and calls the slot at `46C1B3`. It supplies seven stack
arguments after that conversion.

## Calling convention and clipping

| Input | Meaning |
|---|---|
| EAX | Stable original resource handle |
| EDX, EBX | Physical source X, Y |
| ECX | Source/destination width |
| Stack +4 | Source/destination height |
| Stack +8, +12 | Destination X, Y, relative to current viewport |
| Stack +16, +20, +24, +28 | Red, green, blue, alpha, each 0–255 |

`49E480` uses `RET 0x1C`. The generated source hook consumes the return address
and those arguments with `esp += 32`, preserving original callee-saved
ESI/EDI/EBP. The adapter returns 0 while the native session is inactive and 1
when handled. It does not change the emulated registers or flags itself.

Original `49E498..49E505` and `49E8D9..49E90B` clip left, top, right and bottom
in that order. Left/top clipping advances the source origin by the removed
amount; right/bottom clipping shortens the source rectangle. An empty result
returns before touching colour arguments or acquiring an image. The viewport
origin is applied only after clipping. The native adapter preserves this early
empty behavior, including an offscreen unregistered handle.

The output is a TL/TR/BR/BL quad with original depth and reciprocal W both 1,
submitted as triangles `(0,1,2)` and `(0,2,3)`. The pure decoder uses wide
intermediates to avoid signed C overflow on malformed coordinates. Visible
source crops must remain within a physical image up to 4096×4096, and viewport
dimensions must be positive and at most 16384. A rejected decode leaves its
output unchanged. These safety bounds do not claim original integer-wrapping
behavior for arbitrary corrupt inputs.

## Image storage and material state

The original acquires the image through its handle (tagged handles call
`47F8B8`), obtains the old texture slot from TEX+4, and uses a 72-byte image
registration at `5429E0` plus its 24-byte atlas record at `5694D0`. Its UVs are
`(physical source coordinate + image atlas offset) / atlas dimension`. It
releases the image with `47F888` after queueing the quad.

The native cache already owns each physical image independently. Therefore the
same physical crop uses `source coordinate / physical image dimension`, with
no legacy atlas offset. The adapter resolves the stable handle through
`gp_engine_texture_find_handle`; it does not acquire an unowned raw pointer or
bypass resource lifetime/revision tracking.

Unlike `49C778`, **this routine does not transpose TEX storage bit 1**. Its only
texture flag test is bit 0, which selects transparency. The oracle exercises
all 256 original flag-byte combinations: bits 1–7 do not change this primitive's
coordinates or material decisions. Packed pixel decoding remains the existing
canonical resource decoder's responsibility.

There is a material-state distinction that prevents reusing the existing
scaled-sprite adapter unchanged:

- Vertex RGBA is packed at `49E574..49E5CE`, before the general opacity option
  can override the working alpha used for selecting render state.
- If `579604` is zero, `49E91D` forces that working alpha to 255. It leaves the
  already written vertex alpha intact.
- A keyed texture with `5796A0` nonzero enables blending again through
  `49E7F9..49E9D0`, including when general opacity is disabled. In that case,
  the caller's original vertex alpha still applies.
- A keyed texture with `5796A0` zero enables original colour-key state instead.

The exact blend decision is:

```
(general_opacity_enabled && caller_alpha != 255)
    || (texture_is_keyed && keyed_alpha_supported)
```

The pure result retains raw caller RGBA and reports both blend and colour-key
selection. The native UI renderer uses canonical transparent texels; the
adapter changes submitted vertex alpha to 255 only when original blending was
disabled. This preserves transparent source pixels while ignoring caller alpha
for originally opaque draws. The keyed re-enable case retains caller alpha.

## Implementation and validation

`src/render/engine_tinted_sprite.c/.h` contains the pure decoder and entry
contract. `src/render/engine_bridge.c` implements the checked original-memory
adapter using its existing active view and owned texture cache. The root
integrator owns the generated `49E480` hook, manifest and build registration.

Validation completed for this bounded component:

- `tests/native_tinted_sprite_original.py` runs the exact hash-pinned lifted
  routine in an isolated arena and compares 16,384 cases. These include all
  original flag-byte values, physical non-square images, random RGBA, alpha
  0/128/255, both general/keyed alpha states, both prior blend states, all four
  clipping edges, viewport origin, nonzero old atlas offsets, empty output,
  tagged/direct handle references, balanced pins, stack cleanup and preserved
  registers. Original coordinates, canonicalized UVs, depth, reciprocal W,
  raw colours and material state agree. ASan/UBSan passes. Report:
  `local/stage3/next-49e480/original.json`.
- `tests/native_tinted_sprite.c` tests the real bridge against a bounded
  original-memory reader and owned-cache mock, as well as the pure decoder.
  All 256 flag values and alpha state combinations pass. It verifies inactivity
  causes no reads, offscreen output avoids resource/colour reads, viewport
  origin, visible bounds rejection and unchanged decode output on error.
  Optimized and ASan/UBSan runs pass.
- `tests/native_tinted_sprite_pixels.c` uploads asymmetric 32×16 textures and
  compares every rendered pixel to an independent source-pixel calculation.
  Its 20 visible draws cover tint, keyed transparency, general opacity,
  alpha 0/128/255, storage flags, all clipping sides and viewport origin. The
  private Mesa GL fixture passes at 0 and 4 samples in optimized and
  ASan/UBSan builds. Exact 2 samples is explicitly unsupported by this driver.
  Report: `local/stage3/next-49e480/gl/results.json`.

The unit links the test, `engine_tinted_sprite.c`, `engine_bridge.c` and libm;
unrelated bridge dependencies are strict aborting test stubs. The pixel fixture
links its test, `engine_tinted_sprite.c`, `native_render.c`, SDL2, GL and libm,
and runs through `tests/native_render_driver.py` on a private display.

These are original-routine, adapter and nearest-sampled synthetic GPU checks.
They do not establish hardware GPU behavior, full original menu artwork,
complete frontend or mission acceptance, audio, or a Windows port. No game was
launched by these fixtures. The subsequent root-owned native boot 11 passed
`49E480`, reached the main menu and briefing, and stopped at the separate
unsupported `496530` primitive. This is bounded frontend progress, not a full
gameplay acceptance claim; captures and log are under
`local/stage3/native-session-boot11/`.

## Future Windows portability

Clipping, original state interpretation, raw colours, physical UVs and the
original-routine oracle are portable. The native backend must retain the same
keyed-alpha re-enable rule and resource lifetime. SDL/GL creation and driver
sampling need independent Windows validation; no Windows wrapper or platform
accommodation is introduced here.

## Integrated boot11 result

The integrated build passes48 CTests. Actual private boot11 passes this callback,
reaches the supplied main-menu and Mission1 briefing artwork, then stops
explicitly at missing polygon496530. A suspected font reflection was checked
against the original software renderer and not confirmed: matching title
silhouettes have IoU0.893 versus0.391 horizontal/0.482 vertical reflection.
The original font is highly stylized. No cosmetic source change was made.
Full menu acceptance remains open. See
`evidence/native-tinted-sprite-stage3.json` and the retained boot11 captures.
