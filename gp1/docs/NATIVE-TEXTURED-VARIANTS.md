# OEM textured polygon variants: geometry and material boundary

**Current integration — 2026-11-02.** These callbacks are integrated with the
active native material owner and GPU backend. The standalone decoder/no-hook
statements below describe the earlier investigation. The later edge-regression
section and [NATIVE-RENDERER.md](NATIVE-RENDERER.md) describe the active path.

## Combat edge-stream correction — 2026-11-03

The user reported a Mission 4 crash on the first shot at an enemy, using their
latest save. The saved crash identifies callback `498430` and the error
“Disconnected projected polygon.” The native linked-texture decoder required
every edge to connect into a closed ring. The original helpers `4988E0` and
`49ADE0` instead consume a sequence of edges and specify which endpoint to use
even when endpoints repeat or adjacent edges do not connect. Thus the native
validation could abort on geometry the original renderer would draw.

`engine_geometry.c` now follows those original choices for textured faces.
It compares the first edge's A endpoint against both endpoints of the next
edge: a match starts at B, otherwise it starts at A. Each subsequent vertex
comes from the previous selected endpoint; the next endpoint is B when the
current vertex matches A, otherwise A. Texture coordinates follow the selected
endpoint *slot*, not pointer equality, because A and B can refer to the same
vertex while carrying different texture coordinates. The decoder emits the
original triangle fan; it does not discard the offending polygon. Both the
scalar comparison path and the unclamped GPU path share this correction.

This applies to lit and fullbright linked textured callbacks (`498430`,
`498440`, `49A668`, `49A678`). Flat faces keep their previous topology checks.
Checked memory reads, nonzero required pointers, cycle rejection, the bounded
vertex capacity, depth checks and minimum triangle size remain in force.
Failures leave the caller's output unchanged and still report an error.
Material state, GPU clipping, Haze, Lensflare and saved settings are unchanged.
There is no new option or legacy graphics fallback.

The expanded `tests/native_linked_textured_original.py` compares valid rings,
disconnected streams, repeated endpoints and open tails against the hash-pinned
original routines. The previous decoder fails the expanded fixture. The final
correction passes 32,768 cases and 105,043 ordered state events in both optimized
and address/undefined-behaviour sanitizer builds. The original lifted-code
oracle retains its existing alignment-sanitizer exclusion. Geometry unit tests
also check endpoint-slot UV selection and cyclic-list rejection without output
mutation. All 112 CTests pass on the private GPU display.

Private Mission 4 runs use copies of the user's current save/configuration and
explicit mission selection: Continue from that save opened Mission 2's loadout.
The corrected build completed 55 seconds of private play, including single and
sustained firing with a visible cannon impact; all owned game/audio processes
were cleaned up. The preserved old binary also survives the scripted initial firing, so these
runs do not reproduce the user's exact enemy encounter. The regression establishes
the reported rejection mechanism and original-code parity; it is not a claim
of full campaign or Windows acceptance. Build identities, runtime results and
source hashes are in [combat evidence (reference)](HISTORICAL-REFERENCES.md#ref-1fb1b92fd497).
The prior binary and source are preserved under
`local/combat-polygon-20261103/baseline/` for diagnosis; restoring that binary
also restores the reported rejection. No performance improvement is claimed.

`499138`, `499608`, `49B5E4`, and `49B5F4` are original engine callbacks.
The first pair reads indexed projected vertices and per-corner unsigned 16-bit
UVs from `53E000`; the second pair wraps `49BC80` with opacity 255 or the
current `579608` opacity. The shared body uses the same projected signed
high-word depth, while the indexed pair clamps X/Y to the viewport and the
shared body does not. All four use the original fan order and texture table at
`5429E0 + 72 * uint16[EAX+4]`.

`engine_textured_variants.c` checks the original source records and returns
direct native vertices. It does not read a D3D execute buffer or construct
legacy graphics commands. Texture table `+0` is the owning resource handle
stored by original registration `4A1CB4`; table `+0x44` selects a 24-byte
texture-state slot at `5694D0`, whose `+8` value is the legacy texture binding.
The native resource cache must resolve the owning handle, never reinterpret
that legacy binding as a TEX descriptor address. UVs are normalized from the
original unsigned 16-bit domain; original atlas scale and placement do not
enter native vertices.

The isolated original lifted-code oracle passed 8,192 cases and 146,216
vertices, comparing positions, original projected Z, reciprocal W, UVs,
packed tint/opacity, fan count and register/stack preservation. All four
entries use `RET 0`; a future hook consumes the four-byte return address.
The test sets original texture scale to `1/65535` with zero atlas offset so
it can compare native UVs directly. A separate bounded unit fixture tests
missing records, source counts, depth and opacity, and the indexed/shared
clipping difference. The oracle does not certify raster output or a game run.

## Direct GPU edge clipping

The exact OEM decoder retains the indexed callback's per-vertex viewport clamp
for original-code comparisons. That clamp changes projected X/Y without
changing the corresponding UV or reciprocal W. A polygon crossing a screen
edge can therefore squeeze its texture across the visible part of the face.
The native GPU draw uses a separate decoder mode that retains the engine's
unclamped projected X/Y and submits the same topology, UV, depth, reciprocal W,
colour and material state. OpenGL clips the polygon at the viewport edge and
interpolates those attributes at the actual intersection. The original source
near/far depth validation and positive reciprocal W remain in force.

`native-textured-clip-pixels` renders source-decoded indexed triangles with
unequal projected depths and both left/right edge crossings at 4:3 and 16:10.
It samples real texture pixels against analytic perspective interpolation.
This is a native output correction to the OEM's indexed viewport clamp;
same-scene game capture is still needed to establish how much of the reported
facade distortion it resolves.

## Material state needed before integration

Original registration `4A1CB4` maps TEX flags `0x200`, `0x400`, `0x800` from
descriptor byte `+7` to texture table byte `+5` bits `0x10`, `0x20`, `0x40`.
The `0x800` branch in these callbacks controls original render state `0x21`
(stippled alpha), then still submits the triangle fan. It is **not** a
depth-write branch. These routines issue no `ZWRITEENABLE` state-14 command.
This corrects the older handoff description; depth-write ownership remains
inherited and must be established separately.

The original cached material word `57963C` includes colour-key bit `0x4`,
alpha-blend bit `0x8`, stippled-alpha bit `0x10`, and blend-factor mode bits
`0xC00`; `579644` contains the desired factor mode. Original state values
for source/destination blend are at `5429B8..5429C4`. `499608` with general
opacity disabled (`579604 == 0`) leaves the previous blend-enable state
intact. `499138` clears a previous blend state and may then re-enable blend
or colour key according to source face byte `+6` and `5796A0`. Other native
primitive adapters currently submit independent draw classes without
maintaining these original cached states. A future adapter must initialize
and track the effective blend, key, stipple, factors and depth-write state
across *all* active primitive families, and explicitly reject unsupported
states. Reading a possibly stale `57963C` value or guessing an opaque draw
would change inherited material semantics.

Therefore this module deliberately has no native submission adapter, bridge
hook or generated integration yet. The normal reference renderer is unchanged.

## Current native GPU edge regression (2026-11-02)

Both indexed and linked textured bridge paths now preserve projected XY for GPU
clipping. `native-textured-clip-pixels` feeds actual source records through each
decoder and compares perspective-gradient pixels across left/right edges at
4:3 and16:10. The original scalar decoders remain unchanged for OEM differential
checks. GPU indexed reads copy checked index/UV arrays and complete projected
vertex spans, then commit only the validated vertex/index counts. Unused output
capacity is preserved and failed reads leave all output unchanged. The older
integration-limit discussion above describes the earlier reconstruction stage;
current native material/lifecycle integration is documented in NATIVE-RENDERER.

## Live material correction — 2026-11-02

The edge pixel fixture now exercises the complete live material owner instead
of constructing a GPU material directly. The original scene can select state
4=0; the explicit projected-3D adapter selects perspective-correct UVs while
retaining that original logical state. Ordinary UI/sprite adapters keep the
OEM interpolation policy. Unequal-depth gradient checks cover both source
representations and both edges in 4:3 and 16:10. See
`EDGE-RENDERING-20261102.md` for reached-state evidence and projection limits.
