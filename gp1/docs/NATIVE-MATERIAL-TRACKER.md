# Native logical material-state tracker and session owner

**Current integration — 2026-11-02.** The tracker is connected to the active
native session, scene transitions and primitive adapters. The sections below
preserve the incremental decoder/oracle history; statements that a particular
slice did not wire live hooks describe that slice. Current depth, projected UV
and keyed-additive policies are documented in
[NATIVE-RENDERER.md](NATIVE-RENDERER.md) and
[NATIVE-MATERIAL-RESOLVE.md](NATIVE-MATERIAL-RESOLVE.md).

## Session owner boundary (2026-11-01)

`gp_engine_material_owner_begin` now consumes the complete 18-event
`gp_engine_material_initial` result in order. It verifies that packet and
the four cache/token outputs against the supplied source inputs before
committing a new owner. The tracker records every initializer state ID,
including 4 (perspective), 17/18 (filter selection), 26 (dither), and the
other setup states 2/8/21/22/28/29/34. Every field has an independent
validity bit. Source setup leaves state 1 (physical device texture binding)
and state 14 (depth write) unknown; a zero `579640` cache token does not
establish either one.

The owner stores current/desired cache words (`57963C/579644`), both token
caches (`579640/579648`), and scene globals. Its
`gp_engine_material_owner_apply_scene` accepts the decoded `494A18` result
only when the supplied pre-scene snapshot matches its owned globals, then
applies every packet event in order and commits the after-globals together.
Invalid packets or mismatched snapshots leave the owner unchanged. The
source decoder remains responsible for packet-overflow preconditions and
source reachability; this owner does not claim a real HAL observation.

`GP_ENGINE_MATERIAL_NATIVE_ALPHA27` is a deliberate native full-feature
profile. After replaying the source-selected blend pair and other setup
values, it selects state 27 for later alpha transitions, disables stipple,
and establishes caller-provided native texture binding and depth-write
defaults. Those four policy operations are counted separately from the
18 original events. It also clears the stipple cache bit and sets the token
caches to the chosen native token so later cache comparisons agree with the
deliberate native binding. The caller must make the corresponding graphics
state real; the owner itself is a logical record. `SOURCE` retains the
original validity gaps. `gp_engine_material_owner_missing` reports the
full represented-state validity mask, separate from the earlier subset
helper.

`tests/native_material_owner.c` covers both original selector IDs (27/33)
under source and native profiles, all initializer fields, a six-event scene
transition, device-mode-off no-event copies, and atomic rejection of a bad
initializer packet, stale scene baseline, and bad scene event. Optimized
and fail-fast ASan/UBSan standalone runs pass. The separate live adapter
mirrors owner cache state to OEM memory and resolves native draw state;
this module itself remains independent of OEM memory and GL.

`src/render/engine_material_state.c/.h` records ordered original D3D
render-state commands without touching GL or OEM memory. The polygon, line,
rectangle, and auxiliary primitive live adapters now call its reached-state
helpers before drawing. Other callback families are integrated separately.

## Source-backed contract

`gp_engine_material_begin` models the relevant packet emitted by original
`4A09D0` (`generated/recomp_0101.c`): state 9=2 at `4A09FB`, state 7=0 at
`4A0A0B`, state 33 from `5795B8` at `4A0ABF` or `4A0C4E`, state 41=0 at
`4A0AD3`, selected state `5429C8`=0 at `4A0AFC`, then states 19/20 at
`4A0B0E/4A0B3D`. Setup accepts the actual mode-selected source/destination
blend values. `5429C8` is 27 in the common setup and 33 in the alternate
setup (`generated/recomp_0092.c`, `4941AF..4941E3`, `494856..494886`).
When 33 is selected its later zero packet overrides the earlier stipple
setting; alpha-blend enable 27 remains unknown. Texture cache `579640=0`
at `4A0A3F` does not emit a texture-handle command, so actual binding remains
unknown. Neither this packet nor the four candidate textured bodies establish
depth-write state 14. The tracker starts that field unknown.

`gp_engine_material_apply` accepts states 1, 2, 4, 7, 8, 9, 14, 17, 18,
19, 20, 21, 22, 26, 27, 28, 29, 33, 34, and 41 in event order. Unknown
IDs and invalid boolean values fail without mutation. `missing` requires all
represented fields to be known; this deliberately remains nonzero after
initialization. State 1 is a legacy device binding token; the stable owning
resource handle for the native cache lives at registration record `+0` and
is a different identity. Even a complete logical record lacks that
registration-to-resource lookup and cannot be handed directly to
`gp_render_draw_material`. Stipple
state 33 and colour key 41 also need source-backed GL behavior before a
material translation can accept enabled cases.

## Skipped side effects in the current 35 hooks

This static scan uses the manifest's `implemented` list and the corresponding
lifted `sub_XXXXXXXX` function bodies. A direct-write means a source
`MEM8/16/32(0x57963C/3D/640) =` instruction in that body, including branches
not necessarily taken on every call. It excludes indirect callees and pointer
aliasing. A source hook skips the original function, so its cache write is
skipped unless the adapter explicitly reproduces it.

| Direct writes | Implemented entry addresses |
|---|---|
| `57963C` and `579640` (22) | `495020`, `495274`, `495568`, `4958A0`, `495CA8`, `4960BC`, `496530`, `4968AC`, `496C30`, `496FC4`, `497368`, `49777C`, `497BAC`, `497FD4`, `49C2D4`, `49C778`, `49E480`, `49E9F0`, `49EFC8`, `49FD04`, `4A00CC`, `4A6900` |
| No direct write to these three addresses (13) | `498430`, `498440`, `49A668`, `49A678`, `49C2B8`, `4A62E0`, `4A6338`, `4A63AC`, `4A6434`, `4A64CC`, `4A6558`, `4A6614`, `4A7168` |
| Direct `57963D` writes (0) | None of the 35 |

The first group can alter material/texture state that a later `49FA10` draw
would inherit. The module models twenty-one of those bodies' reached state
tails and the cached/post-creation material continuation of `4A6900`.
The six line entries, six polygon entries, rectangle, and two auxiliary
entries now apply reached transitions from their live adapters. Remaining
hook families need their own wiring. No cache-writing entry remains wholly
unmodeled, but `4A6900`'s DirectDraw/COM
resource-creation operation is outside the image helper. An adapter must also
account for original non-hooked
callbacks that write `57963C/3D/640`. Reading the OEM cache after an earlier
native hook would be stale.

## Verification and limit

`tests/native_material_state.c` exercises common/alternate setup, an ordered
opaque → translucent → keyed → untextured → inherited sequence, missing-field
gates, and rejection without mutation. It passes with `-O2 -Wall -Wextra
-Werror -pedantic` and with ASan/UBSan fail-fast. The host runs tests under
ptrace, which makes LeakSanitizer abort before `main`; the sanitizer run used
`ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:abort_on_error=1` and
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`. No leak-producing code is
in this module. The eight polygon and six line variants plus the sprite,
rectangle, two auxiliary callbacks, cached image, and three UI callbacks
below have
original-lifted-code differential oracles. A complete **mixed-family** oracle
and a private GL pixel
fixture are still missing. No game or campaign test was run.

## Eight polygon-variant state tails

`gp_engine_material_polygon_variant` models only the reached state block in
`496530`, `4968AC`, `496C30`, `496FC4`, `497368`, `49777C`, `497BAC`, and
`497FD4`. It takes the
current OEM cache word `57963C`, cached device texture token `579640`, and
opacity switch `579604`, then returns the new cache and up to three ordered
`(render_state_id, value)` events. It applies those events to the logical
tracker in the same order. The caller must prove that the polygon survived
the original geometry/culling path and reached its state packet; a culled
polygon has no such effects. The six installed polygon entries now call
this helper from their live adapter.

| Original entries | Shade transition | Selected 5429C8 transition |
|---|---|---|
| `496530`, `968AC`, `96C30`, `96FC4` | If bit 2 set, emit `(9,1)`, clear bit 2 | `496530`/`96C30`: if bit 8 set, emit `(27/33,0)`, clear bit 8. `968AC`/`96FC4`: if bit 8 clear **and** `579604 != 0`, emit `(27/33,1)`, set bit 8. |
| `97368`, `9777C` | If bit 2 clear, emit `(9,2)`, set bit 2 | `97368`: disable as above. `9777C`: conditional enable as above. |
| `97BAC`, `97FD4` | If bit 2 clear, emit `(9,2)`, set bit 2 | `97BAC`: disable as above. `97FD4`: conditional enable as above. |

Before either transition, every variant checks `579640`; if it is nonzero,
the original emits `(1,0)` and clears that cache. The event order is always
texture → shade → selected alpha/stipple. These branches appear at
`49674D..496840`, `496ACA..496BC6`, `496DFD..496F67`,
`497192..497309`, `4975CF..49771E`,
`4979F4..497B50`, `497DDE..497F79`, and `49820B..4983B3` in
`generated/recomp_0094.c` and `generated/recomp_0095.c`. Bit 8 can remain
enabled in the three conditional-enable variants when `579604 == 0`; the
helper preserves that inheritance exactly. High cache-word bits are retained.

`tests/native_material_state.c` covers all 256 combinations of eight entries,
two renderer modes, and the four binary branch inputs, including ordered
events and unchanged cache bits. `tests/native_material_state_original.py`
compiles the six original lifted function bodies only after checking the
OEM executable SHA and each body against `oem-seams.json` pins. It compares
the original command packet and both full cache words after every emitted
polygon: **24,576 cases, 23,816 emitted polygons, 23,754 state events** pass
in optimized and ASan/UBSan runs. The native modules use full sanitizer
instrumentation. The private oracle translation unit alone disables UBSan
alignment checks because original packed x86 records are unaligned; ASan and
other UBSan checks remain fail-fast. `detect_leaks=0` avoids the host's ptrace
LeakSanitizer startup failure. Both state 27 and 33 are exercised, but an
enabled state 33 still lacks historical pixel-pattern proof and is not a
supported GL material translation.

The newly added `496C30/496FC4` pair shares the first row's flat-face state
tail. `tests/native_material_state_flat_original.py` hash-pins both full
original bodies and the OEM executable, then compares their complete emitted
state packets and full `57963C/579640` cache words. **8,192 cases, all
emitted, 10,924 state events** pass in optimized and sanitized builds. The
native tracker retains full ASan/UBSan instrumentation; the lifted original
translation unit alone excludes alignment checks for packed x86 records.
`49EFC8` and `4A00CC` are separate auxiliary paths, now covered by the
reached-packet helper below. They are not covered by this flat-face oracle.

## `49E9F0` sprite state tail

`gp_engine_material_sprite_49e9f0` models the reached state packet of the
original sprite in `generated/recomp_0099.c`. Its texture command value is
the selected texture-table record's **+8 legacy device token**, reached via
registration record `+4` and texture metadata `+0x44`. It is not registration
`+0`, the stable native owning resource. The helper takes the registration
`+6` bit-0 key flag, global `5796A0` key option, global `579604` opacity
switch, original DWORD alpha argument, both cache words and mode `5429C8`.
It is valid only when the sprite reaches its state packet after clipping.

The original emits state 1 if the token differs from `579640`, then state
9=1 if cache bit 2 is set. It toggles selected state 27 or 33 according to
effective alpha (forced to 255 when opacity switch is zero), updating bit 8.
If the registration's key flag is set, `5796A0 == 0` enables colour key state
41 and sets bit 4 if absent; `5796A0 != 0` instead enables selected state
27/33 and sets bit 8 if absent. Neither key branch turns colour key off.
The order is texture → shade → opacity → key branch, with at most four events.
All other cache bits remain unchanged. This captures source behaviour,
including inherited colour key, without asserting it renders correctly in GL.

The isolated unit covers 1,024 mode/cache/opacity/alpha/key combinations.
`tests/native_material_state_sprite_original.py` pins the OEM SHA and full
original function-body hash before comparing complete ordered state packets
and full `57963C/579640` words: **2,048 reached cases and 3,712 events**
match in both optimized and fail-fast ASan/UBSan runs. The native module has
full instrumentation; only lifted original x86 alignment checks are disabled
for its packed records. No adapter invokes this helper yet.

## Six line-variant state tails

`gp_engine_material_line_variant` models the reached state packet in
`495020`, `495274`, `495568`, `4958A0`, `495CA8`, and `4960BC`. It takes the
same cache fields as the polygon helper, plus OEM opacity switch `579604`
and the original DWORD line-alpha argument. The two palette-indexed entries
(`495020`, `4958A0`) force opaque alpha. The source compares DWORD alpha
against 255 without masking; the material helper preserves that comparison.
The native line decoder can separately reject out-of-range colour inputs.

All six first emit `(1,0)` and clear `579640` if its cached device token is
nonzero. Then `495020`, `495274`, `4958A0`, and `495CA8` emit `(9,1)` and
clear cache bit 2 if it is set. `495568` and `4960BC` instead emit `(9,2)`
and set bit 2 if clear. Finally, the selected `5429C8` state (27 or 33)
becomes **off** if `579604 == 0` or line alpha equals 255; when bit 8 was
set this emits `(27/33,0)` and clears it. Otherwise, if bit 8 was clear,
it emits `(27/33,1)` and sets it. No redundant event is emitted. Command
order is texture → shade → selected alpha/stipple; other cache-word bits
are preserved. The source sites are `49515D..495246`, `4953A9..49553E`,
`4956C2..495875`, `495B03..495B92`, `495E9C..496093`, and
`496310..496508` in `generated/recomp_0092.c` through `_0094.c`.

`tests/native_material_state.c` covers 768 mode/entry/branch/alpha cases.
`tests/native_material_state_lines_original.py` pins the original OEM SHA
and all six lifted function-body hashes before comparing complete command
packets and the two cache words. **24,576 cases and 27,994 ordered state
events** pass in optimized and ASan/UBSan runs. Full sanitizer checks remain
on the native modules; only the lifted original translation unit excludes
alignment checks for packed x86 source records. The existing ptrace host
requires LeakSanitizer disabled at startup. The line helper has no bridge
caller yet; even with it wired, other state-writing hooks and the inherited
resource/depth owners remain unresolved.

## `49FD04` direct-rectangle state tail

`gp_engine_material_rectangle_49fd04` takes an explicit
`reached_state_packet` input because the original returns before any state
command when clipping or a nonpositive extent eliminates the rectangle.
Such a no-draw call leaves both cache words and the logical tracker unchanged.
The adapter must establish reachability using original-compatible rectangle
geometry; the helper does not infer it from only the material inputs.

Once reached, the original first emits `(1,0)` if cached device texture
token `579640` is nonzero, then `(9,2)` and sets cache bit 2 if it is clear.
Finally it toggles selected state 27 or 33 and cache bit 8 according to
`579604` and the original DWORD alpha argument. Zero opacity switch or
alpha exactly 255 makes it opaque. The event order is texture → shade →
selected alpha/stipple, and other cache bits are preserved. This is the
source block at `49FED9..4A009C` in `generated/recomp_0100.c`.

`tests/native_material_state.c` covers 256 reached/no-draw and state-input
combinations. `tests/native_material_state_rectangle_original.py` pins the
OEM executable and full lifted `49FD04` body, then compares full original
command packets and `57963C/579640` cache words across **2,048 cases:
1,024 drawn, 1,024 clipped or empty, 1,536 state events**. Optimized and
fail-fast ASan/UBSan runs pass. The native module remains fully instrumented;
only the lifted x86 original translation unit excludes alignment checks for
packed records. The live rectangle adapter calls this helper on drawn cases.

## `4A6900` image material after cache hit or completed creation

`gp_engine_material_image_4a6900` models the material continuation after
an image cache hit or completed uncached resource creation. It accepts the
background device token at `5694D8`, six tile device tokens from
`579500 + 4*tile`, and a route. The original calls `494ED4` at `4A6981`
before the tile loop; that callee **unconditionally emits `(1, 5694D8)` and
sets `579640` to the background token**. Each tile then emits three commands,
even if its token or current logical state already has the requested value:
`(1, tile_token)`, `(5429C8, 0)`, `(9, 1)`. After each tile the original
sets `579640` to that token and clears bits 1 and 3 of `57963C` with a
byte mask `0xF5`, preserving all other bits. The result records all **19**
events in order and the final full cache words. The source is
`494FA1..494FB9` in `generated/recomp_0092.c` and `4A6BD8..4A6C47`
in `generated/recomp_0108.c`.

The original returns without a packet when the image index is negative, or
when the cached-route gates fail and the image resource table entry is null:
`57969C == 0`, `57962C` bit 1 clear, or caller argument flag bit 0 clear.
The helper's no-draw route is valid only when the caller has proven one of
these exits. A failed cached-route gate with an existing image resource can
instead enter `4A7050` and perform an uncached resource operation. A missing
cached-image flag at `5689F8` enters `4A6CF6` to create six tile resources.
On successful completion, `4A7024..4A7038` sets the cached flag and jumps
to `4A6981`, sharing the same 19-event material continuation. The
`POST_CREATE` route **fails without mutation** unless the caller explicitly
reports completed creation and supplies all six resulting device tokens.
The helper does not create surfaces, inspect HRESULTs, or infer tokens from
an incomplete operation. Indirect DirectDraw/COM effects remain outside its
contract.

`tests/native_material_state_image_original.py` pins the OEM SHA, the full
original `4A6900` body, and the full `494ED4` callee body. With both
unaltered bodies, it compares the background and all six tile command packets
and full `57963C/579640` cache words: **640 cases, 128 cached draws, 512
early no-draw exits, 2,432 ordered events**. A second run hash-checks the
same bodies and uses a test-only controlled jump from the uncached branch
to the original `4A6981` material continuation reached by `4A7038`:
**128 continuations and 512 early exits, also 2,432 events**. This verifies
the continuation, **not** the external creation operation or its success
conditions. Both modes pass optimized and fail-fast ASan/UBSan builds. The
native module is fully instrumented; the lifted x86 translation unit alone
excludes alignment checks on packed records. No bridge invokes the helper.

Correction to checkpoint N025 and its JSON evidence: its 18-event/2,304-event
claim counted only the six tile packets because the oracle stubbed `494ED4`.
The corrected full cached-callback count is 19 events per draw and 2,432
events across the same 128 draws. The earlier evidence does not establish
parity for the skipped background bind.

## `49EFC8` and `4A00CC` auxiliary UI state tails

`gp_engine_material_aux_variant` uses the same reached state packet as
`49FD04`: optional `(1,0)` clears nonzero `579640`; optional `(9,2)` sets
cache bit 1; then the selected state 27 or 33 toggles with `579604` and the
original DWORD alpha argument, updating bit 3. The event order is texture
→ shade → selected alpha/stipple, with at most three commands. The full
`57963C` word retains all unrelated bits. This packet appears at
`49F14C..49F300` in `generated/recomp_0100.c` and
`4A0305..4A04DD` in `generated/recomp_0101.c`.

The source `49EFC8` point-quad body reaches its packet for valid point
inputs, even when its four points are outside the viewport. It has no
geometry-clipping no-draw branch; the helper rejects a false reached flag
for this entry. `4A00CC` checks rectangle clipping and nonpositive extent
before state emission; no-draw leaves both cache words and logical state
unchanged. Its reached flag must be derived from original-compatible
geometry, including the optional endpoint extension.

The unit test covers 384 accepted mode/reach/cache/alpha combinations plus
rejection of false reach for `49EFC8`. The private
`tests/native_material_state_aux_original.py` pins the OEM executable and
both complete original bodies, then compares ordered command packets and
full `57963C/579640` words in **4,096 cases: 3,072 drawn, 1,024 empty,
4,608 state events**. It includes offscreen `49EFC8` points and four
`4A00CC` no-draw causes. Optimized and fail-fast ASan/UBSan builds pass;
the native tracker remains fully instrumented, while only the lifted x86
translation unit excludes alignment checks on packed records. No bridge
invokes this helper.

## Three UI callbacks through the logical tracker

The existing `engine_ui_material` decoder models `49C2D4`, `49C778`, and
`49E480`, including original texture-table state-1 binding, shade, selected
alpha/stipple, colour key, and clipped no-draw decisions. The new
`gp_engine_material_apply_ui_result` adapter consumes that decoder's ordered
result without another original-state implementation. It verifies entry,
mode, starting `57963C/579640` cache words, event count, and draw status;
then it applies each event to a copy of the logical tracker and commits the
decoder's complete final cache words transactionally. The device-binding
token remains distinct from the stable owning resource handle. The caller
must pass a result from `gp_engine_ui_material_events` with geometry reachability
established by the corresponding source-backed UI decoder.

`tests/native_material_state_ui.c` covers 2,560 mode, cache, texture,
opacity, key and clipping combinations. The new
`tests/native_material_state_ui_original.py` reuses the existing hash-pinned
original UI oracle and extends its comparison to the tracker's complete
logical state. **24,576 original cases, 37,261 ordered events, and 714
clipped no-draws** pass in optimized and fail-fast ASan/UBSan builds. It
compares both full cache words with the original after each call and replays
the original packet independently into a second tracker for state parity.
Only the lifted original translation unit excludes alignment checks for
packed x86 records. These are isolated tests; the live hooks are not wired
to the tracker.
