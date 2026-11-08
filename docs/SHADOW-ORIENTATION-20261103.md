# Offscreen vehicle orientation and hard shadows — 2026-11-03

Hard shadows are now the normal appearance. The parser fallback and tracked
template use `[Shadows] SoftnessPixels=0`; the user's live file already contained
zero and was preserved byte-for-byte. Positive integer widths up to 512 remain
available for experimental/debug use. Opacity remains 179/255, approximately
70%, with straight-down GPU projection and the existing F4 toggle.

The accompanying correction keeps eligible vehicles' original turning animation
running when their models are outside the view. It does not force hidden meshes
to draw. This addresses the reported case where a moving shadow retained an old
heading until the player looked at the vehicle itself. The current complete
implementation is described in [SHADOWS.md](SHADOWS.md).

## Evidence and cause

The user supplied `2026-11-03 14-14-18.mkv`: 36.784 seconds, 3200×2000 at
60 frames per second. The original was read without modification and copied into
the local evidence folder with matching SHA-256:

`b614080f316757a10b1c3df0467006d151fa0225132b6cf561d5428b68e128ba`.

The inspected contact sheet shows the downward road/shadow views and later views
of the vehicles. The user's temporal observation establishes the visible defect;
the contact sheet alone does not prove a heading froze. Source tracing and the
private runtime diagnostics establish the update mechanism separately.

The existing shadow collector already discovers vehicles independently of mesh
visibility and calls original routine `47A59C` for unseen models. That routine
evaluates a model's cached world transform, but does not advance the animation
that changes its heading. Original outer-frame routine `402038` tests visibility
at `40209A` and can skip the animation. A second read at `402DB6` gates rotation
work, and `401F5A` makes the corresponding expiry decision.

These reads normally refer to a separate spatial component, rather than the SHP
model tracked by the shadow registry. Original setup `401612`/`4018E3` stores the
component's flags pointer in the animation record at offset `94`. Constructor
`47A63C` gives that component type `51E244` and stores its associated model at
offset `18`. The model has type `51E22C` and its own registered lifetime. Private
diagnostics confirmed `51E244` at the animation flag owners. Confusing those two
objects causes every such candidate to fail the model check.

## How the correction works

The guarded source integrator wraps only the three animation/expiry reads. It
keeps the original flag calculation, branch, destination register and execution
order. There are 33 lifted copies of these reads: one expiry copy and 16 copies
of each animation read. Their existing demo IDs remain 51, 52 and 53.

During ordinary play, `gp_demo_tools_animation_visibility` first asks
`gp_native_shadow_animation_visibility` whether an otherwise invisible object
needs animation for shadows. The helper requires an enabled, unmuted native
shadow session and a live mission/player. It runs before the drawing pass opens;
an active-frame requirement here would prevent it from operating.

`gp_native_shadow_caster_needs_animation` resolves the spatial component's model
link, or accepts a direct model reference. It then requires a live registry
entry, a known vehicle resource and a valid transform. The existing owner-chain
check excludes the player and attached player parts. Unloaded archive tags can
identify a known source without loading or pinning a resource. Unknown types,
missing links, destroyed models and invalid/cyclic owners retain the original
decision. Registry removal and address reuse invalidate prior source identity.

Position is lazy too, so the helper calls the existing original transform refresh
at simulation tick `509E90` before measuring distance. It saves/restores the guest
registers around that call. It compares squared three-dimensional distance with
the selected world range at `53DFF4`, using the most recently prepared render
camera origin. Per-axis bounds avoid integer overflow before squaring. No guessed
heading is derived from velocity: reversing and turning remain the original
animation's responsibility.

An eligible read returns its original byte with only visibility bit zero set.
The stored flag is never written. The original animation code then updates its
normal matrices and runs its normal callbacks at its normal tick. No extra tick
is inserted and no hidden geometry is submitted. Later shadow collection refreshes
the resulting world transform and applies its existing receiver-footprint check.
The GPU coverage, owner/depth protection and compositing algorithms are unchanged.

Current receiving faces are unavailable before animation, so the animation range
is intentionally conservative: all otherwise eligible shadow vehicles within the
selected distance may advance, including some whose shadows are ultimately culled.
This avoids tying heading to a previous frame's receiver list. Camera teleports
or range changes can cross that boundary between animation and drawing; this is
not a guarantee of continuous animation outside the selected range.

The original traffic AI can consume animated matrices. Allowing previously
skipped animation therefore can affect offscreen traffic behavior; it is not a
promise of bit-identical simulation to the earlier build. The original movement
and animation rules remain in use, and disabling shadows/F4 restores the original
visibility decision at these reads.

## Recording and replay

The demo wrapper records the effective animation bit through the existing
semantic visibility journal. During replay it consumes that recorded bit without
calling the live shadow helper, consulting the spectator camera, or refreshing a
model first. This matters because spectator views and rendering cadence can differ
from the recorded flight. The existing recorded outer-animation events continue
to own timing and callback order.

No file-layout, revision or site-number change is required. Older revision-5
recordings keep their saved decisions, including any previously skipped offscreen
animation; the fix does not retroactively repair recorded behavior. New recordings
capture the corrected choices. The other 51 simulation visibility sites and all
mesh visibility remain unchanged. See [DEMO-TOOLS.md](DEMO-TOOLS.md).

## Validation and development findings

The final normal executable and private candidate are identical:

`afb8c56d578c2d80e187b1443efb5a71ff8cdfdb80712839d35ab4a21ce1be23`.

The build, **104/104 CTests**, and the executable's live-INI validation pass.
Registry tests cover component/direct-model resolution, current lazy position,
exact distance boundaries, invalid/extreme addresses, owner exclusion,
destruction and reuse. The live bridge test executes the component path outside
an open drawing frame, preserves guest registers and both stored visibility bytes,
and rejects the inactive mission, disabled session and F4-off cases. Demo tests
verify that live decisions are journaled and replay never calls the live helper.
Integrator tests check source counts, migration, idempotence, failure before any
write and unchanged earlier site IDs.

A private 105-second, 3200×2000, 2× MSAA run used hard GPU shadows, copied saves
and hardware-free silent audio. It moved the detached camera over the road,
looked down at shadows from out-of-view aircraft, saved a 35.001-second clip, and
played that clip to its end from the playback camera. The inspected 36-second
capture shows a hard aircraft shadow on the road; the 75-second capture shows
playback from a different view. No shadow failure/overflow or replay mismatch was
logged. This is bounded runtime evidence, not acceptance of every vehicle/mission.

The trace contains 473 sampled offscreen animation queries across 167 model
addresses. All sampled real visibility bits are clear; 79 addresses have changing
orientation matrices across their samples. `game-resolved/pose-analysis.json`
retains those matrices. This is sampled evidence, not an exhaustive record of
intervening visibility or lifetime reuse. Source and regression checks establish
that the returned animation bit does not write real visibility or draw geometry.

The first candidate's active-render-frame guard prevented the animation hook
from running. The second removed that guard but still treated the spatial
component as a drawable model. A bounded diagnostic run exposed the component
type/link and led to the final correction. The second run also selected an older
recording for a different mission; the browser correctly refused playback. The
final run used a new private seed without existing demos and replayed its own new
clip. These attempts remain preserved, not counted as successful pose validation.
A separate read-only inspection attempt was denied by Linux process-memory access
rules; the probe's parent-owned observer and in-game diagnostics supplied the
needed evidence without altering permissions or attaching to the user's game.

All four private runs completed owned cleanup with compositor status 0, no native
child remaining, no audio process groups remaining and their runtime removed.
Normal INI and save hashes are unchanged. The user's game was not controlled.
No rendering-cost check or performance comparison was run, as requested. No
shader algorithm changed, so the earlier GPU pixel fixtures were not rerun merely
to refresh their timestamp. Windows, exhaustive vehicle/camera coverage and the
user's final visual acceptance remain unverified.

## Evidence, maintenance and recovery

[The evidence record (reference)](HISTORICAL-REFERENCES.md#ref-b8b553616d9e) links the
build/test logs, input media provenance, runtime traces, captures and cleanup.
Raw artifacts and the before-change snapshot are under
`local/shadow-orientation-20261103/`. The diagnostic-only rejected-object logging
was removed from the final code; `GP_SHADOW_TRACE=1` retains bounded successful
animation samples for future investigations. Normal launches do not print them.

Maintain the original spatial-component/model relationship, animation-read counts
and demo IDs when regenerating source. Do not set global visibility flags to make
shadows work: those flags are also consumed by unrelated game and drawing logic.
The correction uses portable C and existing guest-call interfaces, but that does
not establish a Windows runtime pass.

With the game closed, the previous executable is available at
`local/shadow-orientation-20261103/baseline/build/gpolice-native`. Restore only that
binary for a full rollback while preserving current saves and INI. F4 temporarily
disables enhanced shadows and this animation-interest override. Positive
`SoftnessPixels` values remain available for separate appearance experiments.
