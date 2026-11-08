# Native original nontextured polygon variants

## Complete bloom coverage audit — 2026-11-06

Plain polygon decoders now retain their source palette selector for selective emission. The material scope resolves the model's reviewed bulb/light slots after OEM palette remapping. All six variants and the two linked plain adapters share the world-only emitter helper; geometry, colour interpolation and original material transitions remain unchanged. See [implementation and validation](SELECTIVE-BLOOM.md#complete-source-and-draw-path-audit--2026-11-06) and [audit evidence (reference)](HISTORICAL-REFERENCES.md#ref-7ef2742b6cbf).


## World depth and shadow occlusion — 2026-11-05

The Mission 4 motel report exposed a general omission in the live material
adapter: all six untextured polygon families decoded projected coordinates and
reciprocal depth, but submitted them with `gp_native_material_draw`, the path
used for non-world drawing. The OEM material state normally disables depth
testing. OpenGL does not write depth while that test is disabled, even with its
depth-write flag enabled. An opaque untextured facade could therefore paint its
colour while leaving the depth of a road or other surface behind it. The later
stencil composite matched that background depth and darkened the facade as if
it were absent. These polygons were also missing from receiver collection.

`gp_native_polygon_variant_entry` uses the projected-world material policy,
matching the flat-colour and textured world paths. The later bloom audit routes
plain faces through `gp_native_material_draw_plain`, which retains that policy
and also supplies the explicitly selected emission gain. In world layer 1, opaque polygons test and write depth;
blended polygons test depth without writing it. Eligible opaque faces reach the
normal receiver observer, so inclined untextured surfaces can receive and block
shadows using their own geometry. In cockpit/HUD layer 2 both depth operations
remain disabled, and menu layer 0 retains original material policy. The change
neither mutates the OEM depth state nor changes source geometry, lighting,
clipping, alpha transitions, textures or the preceding effects-order correction.
There is no motel-specific resource filter or new setting.

The previous geometry fixtures left the live material owner unbound, exercising
a fallback that already chose opaque depth correctly. They did not cover this
fault. `native-depth-layers` now runs all six actual adapters with a bound owner,
three layers and both opacity-switch values (36 cases), checking receiver
notification and preserved OEM state. It fails on the old adapter and passes
on the fix. The GPU stencil fixture draws each real untextured family in front
of a shadowed road and requires the facade colour to remain unchanged. Linking
the saved old adapter into that same fixture reproduces the pixel failure.
The corrected fixture passes with hard/soft shadows and 0/2/4 samples on the
private Intel GPU display. The full ordinary suite passes 114/114.

Private 3200×2000, 2× MSAA Mission 4 runs reached the motel with both the saved
old executable and the rebuilt one. Front and side inspections used F2 free
camera, F3 HUD hiding, T time-stop and F4 shadow toggles on copied saves with
hardware-free audio. The exact aircraft silhouette from the user's close
screenshot was not reproduced in those traffic/camera samples. Thus these runs
establish motel rendering and toggle coverage, while the deliberate old-code
failure and corrected GPU pixel fixture establish the occlusion repair. They
do not establish every motel angle or every asset in the campaign. Two earlier
camera-search runs ended with compositor SIGABRT during cleanup; both removed
the native/audio children. The focused front and side checks exited with compositor
status 0. Windows and other GPU drivers remain untested.

See [shadow guide](SHADOWS.md#untextured-facade-depth--2026-11-05) and
[dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-8570fc77f60b) for the Mission 4
captures, exact build identities, runtime coverage and remaining limits.
The pre-change executable and changed-file snapshots are under
`local/motel-shadow-depth-20261105/baseline/`. To reverse the implementation,
restore the former `gp_native_material_draw` call in this adapter and rebuild;
this deliberately restores the known depth defect. An executable-only rollback
can use the saved `baseline/build/gpolice-native` after exiting the game. Do not
restore the INI or overwrite later unrelated source edits.


`engine_polygon_variants.c` reconstructs six original hardware callbacks from
source polygon/edge records, projected source vertices and original lighting.
It submits native untextured triangles. It neither consumes nor generates
original graphics vertex packets, execute instructions, device objects or
render-cache state. Existing flat/textured decoders remain separate.

The root's normal boot 11 reached `489434 -> 496530` at 9.538 seconds in
`local/stage3/native-session-boot11`. That establishes a real call to the first
family after menus/briefing. Component results below do not establish that a
later whole-game boot or mission completes with the new implementation.

## Source identities and families

The original OEM executable SHA-256 is
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.
The complete lifted bodies are checked against the renderer's existing pinned
manifest before the original-function comparison runs. Only the known native
integration hook is removed in the private oracle.

| Entry | Source representation and lighting | Original body SHA-256 |
|---|---|---|
| `496530` | Indexed polygon, uniform lighting | `ccd6b412aab3f451a84620e2002830bd6b3e50cd16a7c3aa9c11e088f72f9a5f` |
| `4968AC` | Same, material opacity | `0c938a4b5bd2d75f8d4033a792c470bb460a3bdab10aa3bdedafb8ee68ce4df0` |
| `497368` | Indexed polygon, vertex lighting | `b7f9621538d431cc15594d214cad3204440cf3768ed261c78da2589d199fdaf5` |
| `49777C` | Same, material opacity | `30aa93542d01aad0caef88360523d7e835bc5b6b6e26ead5de7c2e03c769fb0f` |
| `497BAC` | Linked clipped polygon, vertex lighting | `38d8e3385d6fe756037e2fdc04ae78dacc0b53c0a969970f9a19d0a501dcfa3a` |
| `497FD4` | Same, material opacity | `ab2493fb9a6f35f2e2f69c9f53481d4dbcf2ef1d547895e8d8b2338ab4445f1e` |

All six use `RET 0`, consuming only the four-byte return address. The first
four ignore incoming EAX and read their polygon from `53E000`; the final pair
takes the linked face in EAX. The original first four preserve EBX, ECX, EDX,
ESI, EDI and EBP. The linked pair preserves those except EDX. The native
adapter leaves all lifted register globals untouched; EAX/EDX return values
are not a declared result and no caller-visible result is reconstructed.

## Source structure and arithmetic

The indexed polygon begins with a uint16 count. The original skips one
count-sized uint16 array, then reads its vertex indices at
`polygon + 2 + count*2`. A uint16 palette index follows both arrays at
`polygon + 2 + count*4`. Each vertex index addresses a 32-byte source record
under `53E020`. The original indexed Gouraud pair limits the emitted count to
32 **after locating the index array and palette index using the original
count**. The uniform pair has no corresponding 32-vertex cap.

The linked face starts with its first edge pointer and an 8-bit palette index
at offset 4. Edges contain next, endpoint A, endpoint B, attribute A, attribute
B at offsets 0, 4, 8, 12, 16. Comparing the first two edges establishes the
initial direction. Subsequent vertices carry the preceding edge's endpoint
attribute, preserving original behavior even if two edge records provide
different attributes for the same position. The last endpoint must return to
the starting vertex; cyclic lists and disconnected endpoints fail explicitly.

Palette RGB6 values come from `5419CC + index*3`. Color calculations are:

| Family | Source intensity | Each output RGB channel |
|---|---|---|
| Indexed uniform | Nonnegative `53E008` | `floor(palette * intensity / 64)` |
| Indexed vertex | uint16 `53DD30 + vertexOrdinal*2` | `floor(palette * intensity / 4)` |
| Linked vertex | uint32 `attribute + 8` | `floor(palette * intensity / 262144)` |

The original vertex-lighting constants are exactly 4 and 1/16 at
`4FD4F8..4FD504`, or 4 and 1/1048576 at `4FD508..4FD514`. Original helper
`4A9F00` temporarily selects x87 truncation toward zero. Consequently the
integer ratios above are exact for the supported nonnegative intensity
domain, without approximation or host rounding-mode dependence. Original
palette bytes above 63, negative uniform intensity, or resulting RGB channels
above 255 are rejected, rather than silently clamped or allowed to spill into
adjacent packed channels.

Opaque original entries place zero in the unused diffuse alpha byte. Opacity
entries pack the original `579608` alpha byte and enable blending when
`579604` is nonzero. The pure decoder retains those original RGBA bytes; the
native adapter selects opaque or blend submission and forces effective alpha
255 when blending is disabled. The oracle starts with coherent original
opacity state: when the global alpha option is off, cached blending is off.
It does not claim to emulate an inconsistent legacy render-cache state.

Source vertex X/Y are signed 16-bit coordinates at offsets 0 and 2. Screen X
adds `5429D0`; screen Y subtracts source Y from `5429D4`. The result clamps
independently to `[0,588AFC-1]` and `[0,588B00-1]`. Source depth is the signed
high half of the word at vertex offset `0x1A`, plus current `53E010`.

The native depth representation uses the existing renderer's supplied near/far
domain and `1/z` reciprocal W. Its depth is
`far/(far-near) * (1-near/z)`. The original prepared packet stores raw Z and a
constant-per-primitive scaled reciprocal W. The oracle compares this explicit
mapping, not literal equality between incompatible depth representations.
The native decoder rejects nonpositive and out-of-domain Z; it does not alter
the projection, fake depth, or disable depth testing to hide unsupported data.

Original `48DF88` restores each queued object's bias from `[EAX+0xC]` at
`48DFA6..48DFA9`. A frame-start copy of `53E010` is therefore insufficient.
The adapter refreshes both dimensions, screen origin and depth bias from the
original source globals immediately before each draw, while retaining the
frame-owned native near/far domain. A focused unit test deliberately changes
origin/bias after capturing the frame view and verifies the resulting vertices.

## Integration contract

Add `src/render/engine_polygon_variants.c` to the native renderer and include
`render/engine_polygon_variants.h` in the sole renderer integrator. Each of the
six guarded original entries can use this hook, with its corresponding entry:

```c
if (gp_native_polygon_variant_entry(0x00496530u, eax)) {
    esp += 4;
    return;
}
```

The adapter uses the existing active-view accessor, draw function and renderer
error string. No bridge change is required. It returns zero only when no
native frame owns the call. Invalid source state during an active native frame
fails explicitly with the original entry and diagnostic; there is no legacy
graphics fallback. Empty indexed polygons return success without a draw.

The bounded native capacity is 256 vertices, preserving the original 32-vertex
cap only for the indexed Gouraud pair. Unknown callbacks, missing pointers,
overflowing addresses, unsupported viewport sizes, invalid lighting and broken
edge lists fail before modifying caller output. It does not claim arbitrary
original integer-wrap behavior for malformed coordinates or oversized polygons.

## Validation and limits

- `tests/native_polygon_original.py` compares **24,576** original executions:
  23,816 emitted polygons and 603,614 vertices. It checks screen coordinates,
  exact source lighting/opacity, raw-depth-to-native mapping, reciprocal W
  scale, zero UVs, original fan indices, shading/blending state, stack cleanup,
  preserved registers and x87 stack/control-word balance. It includes all six
  entries, indexed counts 0–64, the original 32 cap, reversed edge endpoints,
  distinct edge attributes, palette values, clipping, depth bias and opacity.
  Normal and ASan/UBSan runs pass. The native module is separately compiled
  with full sanitizer checks; only the original lifted oracle excludes
  alignment checks because original x86 records contain unaligned words.
  Reports: `local/stage3/polygon-variants/original.json` and
  `local/stage3/polygon-variants/original-sanitized.json`.
- `tests/native_polygon_variants.c` verifies exact lighting fractions and
  truncation, source-count handling, malformed pointers/edges/intensity/depth,
  unchanged output on failure, live draw-state refresh and opaque/blend adapter
  selection. Optimized and full ASan/UBSan runs pass.
- `tests/native_polygon_pixels.c` renders all six families using independent
  input records, unequal vertex depths and material alpha. It checks interior
  colors, near-over-far opaque ordering, alpha without depth writes, successful
  gameplay presentation metadata and the existing native color interpolation
  policy. Private Mesa GL tests pass at 0 and 4 samples, both optimized and
  ASan/UBSan; exact 2 samples is explicitly unsupported by this driver.
  Final evidence: `local/native-polygon-pixels-final/results.json`.

The unit target links the unit C file and `engine_polygon_variants.c` with
libm, including `src/render` and `tests`. Both component fixtures share
`tests/native_polygon_fixture.h`. The pixel target adds `native_render.c` and
SDL2; it uses the existing private-display `native_render_driver.py` runner.
No game, original archive, audio or user display is opened by these fixtures.

The GPU test is **not an original hardware pixel oracle**. The native renderer
currently interpolates diffuse color with perspective correction, as it does
UVs. Historical Direct3D hardware's `D3DPRASTERCAPS_COLORPERSPECTIVE` capability
explicitly distinguishes perspective-correct color interpolation; the name
“Gouraud” alone does not establish an identical policy on every original
device. See the [primary SwiftShader Direct3D capability definition](https://swiftshader.googlesource.com/SwiftShader/+/a70156b5d748a6c4a00bc09476c3299ab0eeac20/include/Direct3D/d3d8caps.h)
and Microsoft's [shader interpolation discussion](https://github.com/MicrosoftDocs/win32/blob/docs/desktop-src/direct3dhlsl/dx-graphics-hlsl-writing-shaders-9.md).
No shared shader or interpolation API was changed in this slice. An original
software callback pixel comparison or representative original hardware result
is still needed before claiming a historically exact interpolation policy.
Constant colors, UV interpolation and depth projection remain unchanged.

These tests establish bounded component behavior and direct native drawing,
not complete menus, gameplay, combat, campaign progression, hardware-GPU
performance or Windows support. Future Windows work can reuse the portable
source decoders and pinned original oracle, then repeat driver/presentation
and interpolation checks on that backend.

## Current GPU edge policy — 2026-11-02

All six native flat/Gouraud adapters now use a separate GPU decoder variant
that preserves projected XY beyond the viewport. The original API retains exact
OEM clamping for differential tests. Lighting, topology, depth and alpha are
unchanged. The real pixel fixture covers both edges at 4:3 and 16:10 and is now
registered in CTest. The sanitized original oracle passes 24,576 cases and
603,614 vertices. See `EDGE-RENDERING-20261102.md`.
