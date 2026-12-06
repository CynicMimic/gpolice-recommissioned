# Player-centred draw distance — 2026-11-07

Turning in place used to move the distance boundary across buildings and the
inside of the dome. The supplied 23.634-second recording demonstrates that
appearance. Source inspection identifies two cooperating causes: original faces
lose brightness according to their average forward camera depth, and the newer
haze horizon used the same projected-depth domain. A plane at a fixed forward
depth turns with the camera; it does not represent a fixed distance from the
player.

The native OpenGL world pass now uses a spherical distance boundary centred on
the player's world position. The configured draw distance, fade start, and
atmosphere mode's earlier fully-black point are retained as raw world radii.
Changing yaw, pitch, bank or field of view no longer changes the distance assigned
to a given world surface. Moving the player changes that distance. Camera motion
still changes perspective and the actual path through elevated haze, as it should.

This changes the shape of visibility. At the edge of the screen, a point can be
farther from the player than its forward depth suggests, so it may disappear
sooner than under the former plane. It is not an increase in configured range,
and it does not load additional regions or increase traffic population.

The later [culling and precision repair](RADIAL-DISTANCE-REPAIR-20261107.md)
corrects two gaps in the first implementation described by the historical
validation below. It also records the newer SMAA/FOV-80 profile and comparisons.

## Shared distance and atmosphere calculation

The existing preparation seam at `4719AF` snapshots the resolved scene before
recursive dome/city rendering. `src/render/native_haze.c` reads the rendered
region's authored colour and height, the submitted camera position and inverse
projection matrix, and the player's cached world transform. The player is the
entity at `531314`; its transform at entity offset `2C` supplies the world
position at transform offset `68`. It is not the detached camera entity or the
player's heading. Invalid scene, player, projection or range data leaves the
original rendering path available for that frame.

The immutable `gp_haze_frame` records camera minus player in raw world units.
The shared GPU shader reconstructs each surface displacement from interpolated
reciprocal clip W and the inverse camera matrix, adds that offset, and measures
its length. Clip W supplies the original distance without recovering it from
the quantized depth buffer; depth testing itself stays unchanged.

The radii come from camera setup’s raw configured fade/far values at `53DFE8`
and `53DFD4`. The pitch-adjusted city values at `53DFF0/4` remain submission
limits only. The outer visible radius uses the existing atmosphere black point
when the recorded selected range matches the configured far value. Stale range
diagnostics are ignored. This prevents a steep camera pitch from enlarging the
visible sphere beyond the dome’s shorter submission limit.

For background colour, the shader intersects the viewing ray with that same
player-centred sphere. It integrates elevated haze only to the forward exit of
the sphere. Surface transmission converges to zero through the fade band, while
the added haze converges to the exact background value on that ray. A fully
faded surface therefore matches an empty pixel when original geometry culling
removes it. The existing 40%–80% dome-height density ramp, authored RGB, maximum
density and static RGB8 dither are unchanged.

The guarded source integrator changes all 35 lifted copies of the four original
face fade branches to select the original full-visibility path while radial
rendering is pending. This removes the second, angle-dependent darkening before
the GPU applies distance. Original lighting, textures, materials and coordinates
still run. The existing nearest-vertex retention for far-spanning faces remains.
The original average-centre hard rejection and initial object/tile selection
remain conservative upstream gates; the new sphere controls visible distance
inside that submission envelope. No guest distance, AI or simulation global is
rewritten.

Opaque surfaces and their shadows receive the shared distance/atmosphere replay
after world drawing. Deferred alpha effects use the same factors at their own
depths; additive effects receive transmission only. World bloom follows, and
cockpit/HUD/menu layers remain excluded. The old full-visibility branch is
scoped to the pending world pass, so later cockpit lighting does not inherit it.

## Haze off, controls and failure behaviour

There is no new user setting. Existing draw-distance settings continue to select
the radii. Graphics Setup → Haze controls the coloured atmosphere. With Haze off,
the same radial distance fade operates with zero atmospheric density and fades
to black. Turning haze off therefore does not restore the rotating distance
plane. Clear air below the elevated layer also receives the distance fade.

This means the replay can no longer be skipped just because all rays are below
the haze layer: the entire view may contain distance-faded surfaces. Existing
compact coverage storage, depth-equal replay, cutout coverage and stencil
single-application protection remain. The performance comparison below includes
this change in coverage as well as the new distance arithmetic and removal of
original face darkening.

`GP_HAZE_MODE=original` remains a diagnostic fallback for the complete former
original gradient/face-fade route; it bypasses this radial adapter too. Unset it
for normal behaviour. The software-reference backend retains original behaviour.
Restart the game to load the rebuilt native executable. User settings, saves,
artwork and original assets are not migrated or edited.

## Initial validation and performance (historical build)

The adapter tests cover live range conversion across five distances and four
projection scales, stale diagnostics, player-versus-camera anchoring, missing
player fallback, Haze off and world-completion scoping. Guarded integration tests
check all original horizon/cull/fade sites, idempotence and atomic refusal of an
unknown seam.

The GPU fixtures compare fixed world patches with an independent distance and
optical reference through nine combinations of yaw, pitch, bank and nonuniform
projection, both with haze on and off. Some views also offset the camera from
the player. Boundary fixtures compare a present far face with empty sky across
the screen. Existing transparency, cutouts, overlapping surfaces, depth equality,
dithering and interface isolation checks remain. These pass at 0, 2 and 4 MSAA
samples on the local Intel Iris Xe / Mesa renderer. All 120 CTests pass.

Private gameplay measurements and exact build identities are recorded in
[evidence/player-distance-20261107.json (reference)](HISTORICAL-REFERENCES.md#ref-6161541a2b8d).
The measurement harness, copied settings/save seed, captures and per-view frame
counts live under `local/player-distance-20261107/`. Measurements use a private
3200×2000 display at 120 Hz, the saved 2× MSAA settings and hardware-free silent
audio. T freezes the simulation; F2 detaches the camera. The harness verifies
both states and the owned executable identity before setting only that private
camera to the same absolute position and four fixed orientations. Each view gets
two seconds to settle and approximately 5.5 seconds of presentation-frame
counting. Screenshots occur after the measured interval. The frozen camera
measurements represent rendering throughput, not whole-campaign gameplay FPS.

### Measured private frame rates

| Paired runs | Before | Radial distance | Difference |
| --- | ---: | ---: | ---: |
| Initial pair | 40.5 FPS | 39.8 FPS | -1.8% |
| Later pair (final build) | 65.5 FPS | 68.3 FPS | +4.3% |

These are aggregate frame counts divided by measured seconds across four views.
The intermediate repeat changed sharply from 40.7 to 72.9 FPS partway through
the frozen scene, so it is retained as evidence of variability and excluded
from a paired conclusion. The cause of that change was not isolated. The small
changes in the two pairs have opposite signs: this establishes neither a
consistent performance regression nor a speedup. Do not attribute the large
absolute difference between early and later runs to this adjustment.

The camera position/orientations and configuration are identical. Separate
input-driven mission starts are not simulation-tick-identical: the player's
frozen altitude differs between runs, and the evidence records it explicitly.
Traffic state and host load are not controlled to replay-level identity. The
final run also returns from F2, resumes T, exercises mouse input and a
pause/resume cycle. All owned native/audio/compositor processes were cleaned up;
all 14 protected settings/save files retain their original hashes.

## Limits and recovery

Original frustum/near-plane clipping and loaded-region selection still depend on
what the camera can see. That is separate from distance fading. Very large
free-camera displacement can exceed the original upstream submission envelope,
so this does not promise visibility from an arbitrary detached location. The
normal cockpit offset is inside the existing atmosphere cull safety gap in the
private check. Broad gate transitions, every model-specific LOD/material effect,
other GPUs, Windows and the full campaign remain unverified. The exact player
pose from the user's video is not reconstructed by the private run.

The pre-change executable and owned source snapshots are under
`local/player-distance-20261107/baseline/`. To reverse this adjustment, restore
only the files listed there, reapply the previous haze integration to a fresh
source lift and rebuild. Do not reset the repository: it contains unrelated work.
The preserved baseline executable is available for an immediate local comparison
with its adjacent copied INI and asset link. Keep newer user settings and saves.
