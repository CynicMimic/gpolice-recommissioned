# Remaining native primitive boundary audit

The OEM v1.19.2 source bodies are pinned in `src/render/oem-seams.json`:
`49F330` `6067fd305d1bbb1a115dc4281b176ad887ba6b5d05d5b98562f6deb69a97d8e9`,
`49FA10` `24b862d62bcdd81d1d56153c0c437ad0010f336b5e6977e99d02ed8be3f5022c`,
`4D54A0` `cf402ea5d90147627054324e73a3e15ca266828994bf2327a51d7a57a6482ca0`,
and `4D54F4` `a117674f0354c35dd700b12dce79e4a905496a487e0270e0c43e0f3e583288b4`.

`4D54A0` and `4D54F4` in `generated/recomp_0147.c` are CPU-side
traversal/dispatch wrappers, not Direct3D writers. The first walks a linked
list at EAX, checks a node field at `+0x21`, obtains two signed endpoint
coordinates, and calls the installed callback slot `52562C`. The second
consumes indexed polygon records through `53E000` and `53E020`, derives
signed endpoint coordinates, and calls the same slot for successive edges.
Neither body accesses `57963C`, `579640`, `579678`, `57968C`, the device, or
an execute buffer; neither calls `4A0D08`/`4A08B8`. They can remain compiled
original CPU code while that callback slot is replaced by a native line
entry. Removing only their native-active primitive guard retains their
original ordering and data updates.

`49FA10` has a native direct adapter in `engine_aux_triangle.c/.h` and a
logical inherited-material transition in `engine_material_state.c`. Its
material depends on the session owner and a uniquely owned registration
for a nonzero inherited device texture token. See `NATIVE-AUX-TEXTURED.md`.

`49F330` is a substantially larger general polygon writer. Its first branch
reads EAX+8 and, when present, resolves a registration through `47F8B8`,
derives UV scale from registration `+0x24/+0x28` and slot dimensions, and
calls `47F888` for reference lifetime. It then builds up to an arbitrary
polygon from EAX+0x10, clips projected vertices at source depth and screen
bounds, assembles triangle fans, and emits texture/shade/alpha/key/filter
state packets. The untextured EAX+8=0 path shares the polygon clip and fan
logic. The horizon caller at `455AB4..455D1D` sets EAX+8 to zero and count
four, but the shape caller at `46D382..46D499` also dispatches slot
`5256E0` with a potentially textured record. Its packet path updates
`57963C`, `57963D`, and `579640`, and can flush through `4A0D08/4A08B8`.
A horizon-only quad substitution would miss the general caller. Native
replacement must reproduce both branches and their material effects; the
original writer cannot execute during a direct native frame because its
packet buffer has no Direct3D consumer.

`engine_general_polygon.c/.h` now decodes zero/one-point state-only calls,
the two-point line, the two-point
widened quad (`57978C=0`), and 3–256 vertex fans with optional registered
texture UV scale/offset. The source transforms only the original two vertices'
UVs in the widened-quad path; its two synthesized vertices retain source UVs.
The widened X offset is +1 except at or beyond the `5429D0` edge, where it is
-1; Y is +1. The adapter in `engine_general_polygon_entry.c` resolves the
original TEX wrapper and registration owner, invokes the original reference
acquire/release callbacks when reached, preserves zero-depth source mutations
and the widened record count, applies the ordered material transitions to
the native session owner, then submits native geometry. The original buffer
flush is omitted because native submission draws immediately.

`tests/native_general_polygon_original.py` hash-pins the complete lifted
`49F330` body and OEM image, then compares **1,024** cases (0–8 vertices,
both texture modes and two-point modes) against source X/Y clamping, depth,
reciprocal W, packed color, relevant UVs, vertex count, full `57963C/579640`
cache words, and ordered state packets. Optimized and fail-fast ASan/UBSan
runs pass. The native adapter fixture `tests/native_general_polygon.c` also
passes optimized and fail-fast ASan/UBSan for untextured fan, widened quad,
two-point line, source-depth mutation, and count mutation. The tested material
flags cover shade, selected alpha, perspective,
key, and min/mag filters. The source flags-low-two value 3 leaves the state-9
packet value unwritten and dependent on old buffer contents; native input
rejects it instead of choosing an unsupported value. Both known call sites
explicitly exclude that value: the shape caller at `46D450` clears the low
two bits before dispatch at `46D499`, while the horizon caller at `455CD7`
clears them then sets only bit zero at `455CE0` before dispatch at `455D1D`.
Thus their reached values are respectively 0 and 1; a future third caller
must be audited before allowing 2 or 3. In the untextured branch,
the original still calculates UVs from stale stack-local texture scale values.
Its material path unbinds state 1, so those UVs cannot affect pixels; the
native decoder sets them to zero. For source count zero or one, the original
still emits a two-index line packet, referencing vertices that this call did
not supply; the native adapter preserves its reached material/cache effects
but skips that undefined geometry. The adapter has no live game/campaign proof.

## Current general polygon GPU behavior — 2026-11-02

Live `49F330` uses `gp_engine_decode_general_polygon_49f330_for_gpu` to retain
offscreen projected XY for GPU clipping, including the original two-point
widened quad. The exact OEM decoder retains its original clamp and passes the
1,024-case sanitized original-code oracle. Texture UV transforms, zero-depth
handling, source writeback, fan topology and material events are unchanged.
The projected draw adapter selects perspective-correct UVs without mutating
logical OEM state 4; this is separate from ordinary UI/sprite submission.
