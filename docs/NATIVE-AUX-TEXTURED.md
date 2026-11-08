# `49FA10` auxiliary triangle: native inherited-material adapter

The OEM v1.19.2 body is `generated/recomp_0100.c` `sub_0049FA10`, pinned in
`src/render/oem-seams.json` by SHA-256
`24b862d62bcdd81d1d56153c0c437ad0010f336b5e6977e99d02ed8be3f5022c`.
The original executable SHA-256 is
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.
`engine_aux_triangle.c/.h` now has a pure geometry decoder and a native entry
adapter. The bridge hook is integrated separately.

## Exact source contract

The routine accepts X0/Y0/X1/Y1 in EAX/EDX/EBX/ECX. Its twelve stack words
are X2/Y2, then three groups of RGB component words, then alpha. It emits three
32-byte original transformed vertices and one triangle. Coordinates are
signed 32-bit values converted to float. All vertices have source depth and
reciprocal W equal to 1. The first vertex has U/V=0/0; the second and third
have U/V=0/0.1 and 0.1/0.1 respectively. Each RGB group is packed as
`0xff000000 | (red << 16) | (green << 8) | blue`. For RGB inputs in the
expected byte range, source vertex alpha stays 255; larger inputs can spill
across packed channels and no caller constraint is known. The routine consumes
**52 bytes** of caller ESP: return address
plus `RET 0x30` for the twelve argument words. It preserves ESI/EDI/EBP.
It does not read a viewport or apply coordinate clipping.

The twelfth stack word is an opacity control. When the global enable at
`579604` is zero, the routine substitutes 255. It compares opacity against
255 and the cached bit 3 at `57963C` to decide whether to emit a render-state
change. The render-state ID comes from `5429C8`: initializer `4941DD` sets
it to 27 (`D3DRENDERSTATE_ALPHABLENDENABLE` in the local Direct3D types) on
one branch, while `494880` sets it to 33 on another renderer-mode branch.
The latter is the original stippled-alpha path. A separate cached bit 1 in
`57963C` controls an earlier state instruction emitted by this body. The
source updates that cached flag; it does not establish the complete state of
the graphics device. See `NATIVE-MATERIAL-STATE-TRACE.md` for the branch trace.

The callback installer `493E94` stores this entry in slot `525650`.
`evidence/native-render-callbacks.json` lists **no direct generated caller**
for that slot. The generated corpus may call it through computed dispatch, so
this is not proof that the callback is unused.

## Native material resolution

The triangle still emits no texture selection or complete blend/depth setup.
The new adapter reads the session-owned material state established by earlier
callbacks. Its dedicated helper replays exactly the shade-2 and selected
alpha-state cache transitions; it leaves the inherited texture token intact.
A zero state-1 token draws untextured. A nonzero token must resolve through
the native registration owner to an actual image; an unresolved token aborts
instead of guessing. The native material resolver also requires validity for
depth, blend, stipple, key, and shade fields.

`tests/native_aux_triangle.c` checks signed coordinates, all three packed
colors, UVs, index order, opacity control, inherited texture-token retention,
ordered shade/alpha events, and a mock live draw that resolves token 77 to a
native image. Optimized and fail-fast ASan/UBSan standalone runs pass. This
`tests/native_aux_triangle_original.py` additionally hash-pins the full
lifted `49FA10` body and the OEM executable, then compares **4,096**
original-function cases across all 32-byte vertex fields, packed colors,
ordered state packets, both cache values and ABI preservation. Both optimized
and fail-fast ASan/UBSan runs passed **4,608** state events. This found and
corrected an earlier UV trace error: vertex three has U/V `0.1/0.1`, not
`0/0.1`. A private GL pixel comparison is still outstanding. No game or
campaign test was run.
