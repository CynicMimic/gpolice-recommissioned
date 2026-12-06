# OEM logical material state: source trace and integration plan

**Historical investigation status — clarified 2026-11-02.** This records the source investigation before material integration. It is not an instruction to keep the native renderer paused. The current implementation is described in [NATIVE-RENDERER.md](NATIVE-RENDERER.md) and [NATIVE-MATERIAL-RESOLVE.md](NATIVE-MATERIAL-RESOLVE.md). The body below retains the original evidence and scope.

This is a read-only source investigation for the paused native OpenGL renderer.
It covers original OEM v1.19.2 executable SHA-256
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.
The generated C is a source-backed lifting of that executable. No material
tracker, primitive hook or game test was added in this slice.

## The state is conditional at initialization

The original capability/setup body in `generated/recomp_0092.c` initializes
the five render-state ID/value globals at `4941AF..4941E3`. The common values
are `5429B8=5`, `5429BC=6`, `5429C0=5`, `5429C4=6`, and `5429C8=27`.
On another renderer-mode branch at `494856..494886`, it writes the first four
again as `5,6,5,6`, but changes `5429C8` to **33**. A further branch at
`494834..494851` changes only `5429B8/BC` to `2,2`. These are mode-dependent
state values; no adapter should hard-code `5429C8=27`. In the local Direct3D
type definitions, state IDs 19/20 are source/destination blend, 27 is alpha
blend enable, 41 is colour-key enable, and 14 is depth-write enable. The
original ID-33 branch is the stippled-alpha path identified by its setup
condition and later cached bit `0x10` use; the precise historical device
rendering of that state still needs a device or source-backed pixel comparison.

`4A09D0..4A0C1B` in `generated/recomp_0101.c` builds the initial render-state
packet and resets `57963C` at `4A0A30`, then sets its baseline bit `0x2` at
`4A0A45` (or `0x3` at `4A0C28`). It sets/clears further bits according to
engine configuration: `0x20` at `4A0A87/4A0C39`, `0x10` at
`4A0AC5/4A0C60`, and `0x0c` at `4A0AF0`. At `4A0C01` it copies the resulting
`57963C` word to `579644`; `4A0C0B` similarly copies `579640` to `579648`.
Thus `579644` is a **desired initial-state snapshot**, while `57963C` is
the changing current-state cache. `579640` is the current original texture
binding cache: for example `49A8B3..49A8E8` compares the requested binding
and emits a texture-handle state change before updating it.

## Direct cached-state access audit

An exhaustive text scan of the current generated corpus, deduplicated by
original instruction address rather than by inlined C copies, found these
direct references. `57963D` and `579645` are the second bytes of the two
32-bit words, so they are included rather than counted as unrelated state.
The counts include reads inside writes. They are a static direct-reference
inventory, not measured runtime hits or a proof that pointer-based access is
absent.

| Location | Unique direct writes | Unique direct reads | Meaning in this trace |
|---|---:|---:|---|
| `57963C` | 165 | 194 | Current cached state, low byte; many family-specific branches |
| `57963D` | 41 | 36 | Current cached blend-factor/key bits, high byte |
| `579644` | 1 | 12 | Saved desired-state word, written at `4A0C01` |
| `579645` | 3 | 13 | Desired-state second byte, also adjusted in `494C28/46/81` |
| `579640` | 37 | 35 | Current original texture binding cache |
| `579648` | 1 | 0 | Saved initial binding, written at `4A0C0B` |
| `5429B8/BC` | 3 each | 14 each | Source/destination blend values, first pair |
| `5429C0/C4` | 2 each | 14/15 | Source/destination blend values, second pair |
| `5429C8` | 2 | 74 | Mode-dependent alpha/stipple state ID |

The low-byte writers/readers span original instruction sites
`494B11..4A6C47`, including every primitive family between `495020` and
`4A04DD`. Key examples are `495178..4951CE` (lines),
`498C34..498C81` (textured faces), `499911..499B16` (indexed textured
variants), `49A8EC..49AD87` (shared texture/material pipeline),
`49F169..49F300` (auxiliary quad), `49F584..49F940` (rectangle/state
transitions), `49FB76..49FCD1` (`49FA10`), and `4A0A30..4A0C65`
(initialization). The saved-state read sites for `579644` are
`498EFC,498FD0,499ACC,499B7C,49AC7C,49AD50,49B461,49B535,49BB3D,49BBED,49C18E,49C23E`;
the only full-word writer is `4A0C01`. The four global ID/value locations
have only the setup writers above; their many readers emit selected state
commands. This inventory is reproducible with a scan for `MEM8/16/32` of
these addresses in `generated/recomp_*.c`, grouping the source comments by
their `0x004...` instruction address.

## Relevant ordered transitions

1. The initial packet at `4A09D0` establishes engine-device state and records
   the cached defaults. Original frontend/world callbacks subsequently share
   this cache. The cache is not reset at the start of each individual polygon.
2. The shared textured pipeline first compares requested texture-state `+8`
   against `579640`; `49A8C1..49A8E8` emits state ID 1 (texture handle) and
   updates the cache if they differ. It then clears inherited bit `0x2` with
   state ID 9 at `49A8EC..49A911` when needed. The selected primitive is
   submitted after the material checks.
3. General opacity uses `579604` and an opacity value. At
   `49A929..49A97E` the code disables the active alpha/stipple state when
   opacity becomes 255. At `49AB70..49AC1B` it enables the mode-selected
   state `5429C8` when opacity is below 255 and the cached enable bit `0x8`
   is clear. `499608` can leave a previous enable state intact when general
   opacity is disabled, so the opacity argument alone cannot choose a draw
   class.
4. The source face/texture flag path at `49A988..49ABEE` can emit state ID
   `0x29` (41, colour-key enable) and update cached bit `0x4`. The code reads
   `5796A0` before that choice. A later material path at
   `49AC38..49AC5F` clears cached bit `0x10` by emitting state ID `0x21`
   (33). The restore block at `49AC7C..49AD87` compares `579644` and
   `57963C` under mask `0xC10`, emits state IDs `0x13/0x14` (19/20) from
   `5429B8..C4`, may emit colour-key state 41, and may re-enable state 33.
   The order matters: these changes can bracket a triangle submission and
   affect the next callback.
5. `49FA10` emits three vertices and one triangle but no texture-handle
   selection. At `49FB76..49FCD1` it reads and updates the same low-byte
   cache and uses `5429C8` for its opacity toggle. Its output therefore
   inherits whatever binding and material state preceding callbacks left.
   Slot `525650` has no direct generated caller in the bounded callback
   evidence; computed dispatch remains possible.

Original registration `4A1CB4` maps TEX bits `0x200/0x400/0x800` to texture
table `+5` bits `0x10/0x20/0x40`. The `0x800` path in the textured callbacks
selects state ID **33**, not state ID 14; it must not be decoded as depth
write. The four proposed textured callbacks and `49FA10` do not emit a
`ZWRITEENABLE` (14) state instruction in their bodies. Their depth-write
state is therefore inherited. A source audit outside these bodies or an
original-device state capture is needed before assigning depth-write behavior
for every phase.

## Safe native implementation plan

Use a frame/session-owned **logical** state record, initialized from the
original mode-specific setup and invalidated on context/session replacement.
It should carry at least current texture identity, source/destination blend
values, alpha/stipple enable, colour-key enable, depth test and depth write,
plus validity for every field. Apply source transitions in their observed
order at each hooked primitive. For a draw, resolve a stable resource handle
through the existing native texture cache and translate a fully known record
to the explicit `gp_render_material`; fail at an unknown or unsupported
combination. Do not use a GL binding left by a previous native draw as the
logical texture source.

Before wiring a tracker, enumerate the state-changing callbacks that are
already hooked: native hooks skip the original bodies, and therefore skip
their writes to `57963C/3D/640`. Reading those globals during a later hook
would give a stale blend or texture state. A narrow state transition adapter
for every active family, or a source-owned state owner shared by the hooks,
must replace those side effects. Keep the normal reference path unchanged.
Test ordering across mixed primitive sequences, not only isolated callbacks:
baseline → textured opaque → translucent → keyed → additive/stipple →
untextured → `49FA10` → resource/phase reset. Compare the original emitted
state changes, cache words and texture identities after every step, then
check private GL pixels and depth. Any unresolved inherited field is an
explicit diagnostic boundary. Campaign progression can be tested by the
user once a playable candidate exists; this trace is no such candidate.
