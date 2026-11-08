# World-anchored dome haze — 2026-11-06

## Distance update — 2026-11-07

The projected-depth horizon and original face-distance fade described in the
earlier sections below are superseded by [player-centred radial distance](PLAYER-DISTANCE-20261107.md).
The 40%–80% height profile, authored colours and coverage renderer remain. Haze
off now retains radial distance fading with zero coloured atmosphere.

The native renderer now uses the active dome's original haze colour to create
height- and distance-dependent atmosphere. Looking up follows the coloured air
above the city; looking down shows clearer air near the ground. Distant surfaces
lose contrast toward the dome colour according to the air between the camera
and that surface. It is no longer a quad painted over the upper camera view.

This is one shared implementation for all missions and domes. It consumes the
loaded scene's original RGB bytes, so red, olive and cyan regions require no
individual mission patches or map editing. Colours are stored in the original
assets, not randomly chosen. [The source and asset study](HAZE-MAP-APPROACH-20261106.md)
records the extracted values and compares the alternative approaches.

## Shape and intended result

The first candidate concentrated density near the ground. The user reported
that it was flipped relative to the intended upper-dome effect. That candidate
is superseded: density now increases with world altitude. Positive world Y is
up. The same world location has the same density regardless of camera pitch,
bank or screen position; a longer path through that air produces more haze.

The later user recording showed a low, heavy tint, segmented disappearance at
the draw boundary, and a large frame-rate loss. The November 7 height adjustment sets the
layer to start at **40% of the loaded dome's original height** and reaches full
density at **80%**. The lower 40% contains no added height haze. These fractions
apply uniformly to all domes; the original GRD region height is read at offset 8.
If that height is invalid, the bounded fallback is a dome height of 327,680 raw
units. Positive Y is up. These are raw engine units, not an established conversion
to physical metres. The original RGB and maximum density `1 / 262144` remain.

For world height `y`, base `b` and transition span `h`, the density multiplier is
`clamp((y - b) / h, 0, 1)`. The internal `ceiling` field stores this transition
span, not a finite top boundary. The earlier 0-to-65,536 ramp is superseded by
this substantially elevated profile. At maximum density a path of 262,144 raw
units transmits approximately 36.8% of its surface colour.

The renderer analytically integrates density along each viewing ray. Its
transmission is `exp(-integrated_density)`, and the visible colour is surface
colour times transmission plus dome colour times the remaining fraction. The
piecewise integral handles rays crossing the ground or full-density height and
has a horizontal-ray limit. [haze_model.h](../src/render/haze_model.h) is the CPU
reference; [haze_shader.h](../src/render/haze_shader.h) contains the shared GPU
formula. A static sub-code-value dither reduces RGB8 colour banding; it is not
cloud noise. There is no animated cloud simulation, volumetric light shaft,
per-mission tuning table or indoor exclusion volume in this implementation.

The user established that destination domes are unloaded until entry and that
entry uses a quick switch covered by a white flash. Accordingly, this feature
owns one active scene profile. It does not load neighbours or mix atmospheres
through gates. Spatially bounded pockets and tunnel exclusions remain possible
extensions; the current profile extends horizontally across the active scene.

## Lowered height profile — 2026-11-07

At the user's request, the shared profile now begins at 40% of each loaded
region's authored dome height and reaches its maximum local density at 80%.
`gp_native_haze_prepare` supplies a base of `top * 0.4` and a transition span
of `top * 0.4` to the existing analytic renderer. Full density is not full
opacity: distance through the air still determines transmission. This supersedes
the previous 60%–90% profile without adding a rendering pass or per-dome edits.
The same fallback height, authored colours, dithering and distance rules apply.

The native executable rebuilt successfully. The existing scene/model assertion
was updated from the old height fractions; both focused model and source
integration tests pass. No new gameplay or performance run was performed for
this tuning change. The lower layer can cover more of a view, so unchanged
frame rate is not claimed. See [build evidence (reference)](HISTORICAL-REFERENCES.md#ref-263a60e6f8d3).
To reverse only this adjustment, restore the adapter's base/span factors to
`0.6`/`0.3` and rebuild; preserve unrelated checkout changes and user settings.

## Scene selection and camera coordinates

[scripts/integrate_native_haze.py](../scripts/integrate_native_haze.py) inserts a
single preparation call at the original world-rendering seam `4719AF`, after
scene and camera setup but before either dome-rendering branch. [native_haze.c](../src/render/native_haze.c) only enables
it for a game world pass with the original Haze option byte `504FDC` enabled.

The original renderer selects the actual scene record at `536024`. The adapter
validates that record against the resolved GRD region table rooted at `514D38`,
then reads bytes 16–18 as RGB. This is deliberately the rendered scene's record,
not the player's region index or an inferred region under the detached camera.
The original gradient uses the player's region; the new atmosphere needs to
follow the scene that is actually loaded and drawn. Region counts, pointers,
projection values and the camera matrix are checked before use. No archive
pointer is retained beyond preparation.

The camera position comes from the current camera entity at `541D60`, position
at offset `16` hexadecimal. The Q14 matrix at `53DEA4`, focal scales at `53E05C`
and `53E05E`, and projection origin at `5429D0/4` reconstruct the viewing ray.
The adapter inverts the same matrix convention used by native shadow receiver
reconstruction. Native depth is camera-projected distance divided by 16. The shader multiplies
by 16 and applies the inverse matrix to recover world displacement. The matrix
includes field-of-view and aspect scaling as well as camera orientation; projected
distance is therefore not interchangeable with raw map distance. The depth
formula retains precision for the native session's very large far plane.

Each frame begins with the profile inactive. A valid world pass copies a small
immutable snapshot of colour, camera and density settings. Missing, tagged or
unresolved scene data leaves the profile inactive, allowing the original haze
path for that frame rather than reusing a previous dome's colour. A new scene
therefore selects its own colour on its first valid world pass without temporal
history or a synthetic colour fade. Frontend frames clear the profile too.

## Rendering order and surface ownership

The atmosphere is integrated with the existing world-effect ordering:

1. Draw opaque world surfaces and their native shadows.
2. Apply atmosphere to empty sky, then replay opaque surface coverage against the completed scene depth.
3. Replay deferred transparent world effects at their own surface depths.
4. Composite world bloom, then draw cockpit and interface layers.

The second refinement replaces the expensive multisampled depth-reading pass.
[haze_pass.inc](../src/render/haze_pass.inc) now records immutable copies of the
submitted opaque positions and indices. At world completion, it uploads that
coverage through a dedicated compact position/index buffer. Adjacent triangles share a draw regardless of
texture; lines or depth-offset surfaces form separate runs. The shader repeats
the main renderer's invariant position expression, so `GL_EQUAL` admits only
samples whose depth matches a visible surface. It does not resample textures:
the existing depth buffer already records texture cutout holes and occlusion.
A fullscreen triangle at depth 1 handles only uncovered sky samples.

The completed shadow stencil is cleared within the conservative haze bounds
and reused as a one-application mask. The first matching surface increments its
sample's stencil value; duplicate coplanar faces and shared edges cannot apply
haze again. Neither scene colour nor depth is copied or sampled. Original depth
and MSAA coverage remain intact for later transparent effects. There is no haze
framebuffer or full-resolution haze texture, and haze no longer requires the
scene depth to be a texture. The optional smoke renderer can still request its
own sampleable targets independently.

The frame owns its coverage copies, and counts reset at each begin. Allocations
are reused and released on renderer shutdown. Checked index/size limits and
allocation failures use the existing explicit renderer error path. Sky and
geometry share one haze shader; the sky has an empty vertex array, while
geometry uses a dedicated four-float position layout. This avoids
reading enabled attributes from an empty geometry stream.

The opaque composite also attenuates the existing bloom emission buffer. Alpha
world effects use their own depth to blend toward the same atmospheric colour;
additive lights only attenuate, avoiding an extra fog-colour contribution for
every light. The projected-material adapter marks depth-tested, non-depth-writing
world materials for this treatment. Screen-space effects without world depth
retain their original presentation. Cockpit, HUD, menus and the later white
transition overlay are excluded from world atmosphere.

The original `451430` horizon routine still executes to preserve its register,
material and guest-state effects. A tightly scoped native flag suppresses only
its pixel submissions while the new atmosphere is active. The shared general
polygon decoder remains available to all other effects. The integration script
wraps all 36 lifted copies of the original `458BF0` call site and validates the
supported executable hash and expected seam counts. `scripts/lift.sh` reapplies
this integration during regeneration.

At 2× or 4× MSAA, the hardware depth and stencil tests select samples belonging
to each actual surface. A near building edge and the far surface behind it receive
their own haze, without averaging their depths. Atmospheric arithmetic runs at
normal pixel shading frequency, like other MSAA materials; this replaces the
previous sample-frequency fullscreen shader. Subpixel arithmetic can differ from
that earlier shader, while the coverage is retained. No AA level or resolution
is reduced. `GP_HAZE_SAMPLE_LOOP` was a diagnostic for the superseded pass and
has no effect on this implementation. All current haze operations use OpenGL 3.3.

A conservative CPU screen bound clips work to rays that could reach the raised
layer before the finite horizon. This is a clipped half-plane, accounting for
pitch, roll, viewport and the current camera's altitude. Entirely clear views
skip the atmosphere pass. The shader performs the corresponding clear-air test
for transparent effects. The original distance fade still operates in clear air.
The main material shader's haze mode is updated only when it changes, avoiding
redundant per-draw uniform calls. World-effect collection still starts even if
both shadows and bloom are disabled.

## Equivalent-output optimisation — 2026-11-07

The optimisation preserves the current 40%–80% height profile, original dome
colours, optical integration, static dithering, finite horizon, depth/stencil
coverage, transparency ordering and selected AA. It changes the work needed to
produce those pixels. No user configuration or map data is changed.

Opaque coverage previously retained each complete 28-byte material vertex,
including texture coordinates and colour that the haze shader never reads.
`haze_capture` now retains just its four original position floats in a 16-byte
record. There is no precision reduction or coordinate reconstruction. A dedicated
vertex array reads those positions from one compact GPU buffer. After trimming,
the retained indices are appended behind the positions in the same reusable CPU
allocation, then uploaded together. This removes the generic draw uploader's
second copy of every vertex while retaining one upload per composite; only the
indices need packing. The vertex shader's
invariant position expression is unchanged, preserving exact depth comparison.
All arrays and buffers belong to the renderer and are released on shutdown.

Before upload, `haze_trim_coverage` computes a four-bit screen-side code for each
position. A triangle or line is omitted from the haze replay only when all its
vertices lie beyond the same side of the existing rounded haze scissor, expanded
by two physical pixels. Submitted reciprocal W is positive, so these primitives
cannot reach a covered sample inside that rectangle. The padding retains line
and MSAA edge coverage. Crossing primitives, overlapping faces and depth offsets
remain intact; run order is unchanged. This is a reduction of the extra haze
replay, not a change to original scene culling or the draw-distance setting.

Trimming happens at world completion, after the final scene profile is known.
It deliberately does not reject packets at capture time: a later profile refresh
could otherwise require geometry discarded using an earlier camera. A reusable
one-byte-per-vertex scratch array and in-place index compaction implement the
trim; empty runs issue no draw. Fully clear views retain the existing early exit.

The shared haze shader is byte-for-byte unchanged from the starting build.
An experimental shortcut reused the horizon integral for fully faded pixels;
it passed exact image comparisons but did not establish a gameplay benefit.
It was removed rather than retained on the strength of synthetic results alone.
The final change therefore leaves all opaque and transparent atmospheric
arithmetic and dithering untouched.

The frozen pre-optimisation renderer and binary are under
`local/haze-opt-20261107/baseline/`. A narrow rollback restores only
`src/render/haze_pass.inc` from that snapshot and rebuilds; the checkout contains unrelated work. Test harness improvements can
remain. [Optimisation evidence (reference)](HISTORICAL-REFERENCES.md#ref-617c7e512edf) records exact
builds, image comparisons, timings, preservation checks and remaining limits.

## Following the configured draw distance

The original implementation integrated the background almost to infinity while
integrating geometry only to its visible surface. A fully black, distance-faded
face could therefore retain a different atmospheric colour from the backdrop.
When the engine removed that face, the colour jumped. The supplied recording
shows segmented disappearance consistent with that mismatch; the controlled
GPU regression reproduces and fixes this boundary case. No candidate-selection
rules or INI draw-distance values were changed by that first refinement.

Preparation now reads the active camera's raw far distance at `53DFF4` and the
projected far/fade values at `53DFF8` and `53DFFC`. The shader uses those
projected endpoints directly, in the same domain as decoded surface depth. This
follows the actual camera range,
not a hard-coded distance or just the startup INI value. Original, percentage,
unlimited and atmosphere settings use the same path. In atmosphere mode, the
existing `world_options` diagnostics supply the earlier fully-black point,
provided that their recorded far distance matches this camera. That raw black
point is converted with `projected_far / raw_far`. This preserves
the mode's invisible safety gap before culling; stale diagnostics are ignored.

The background integrates only as far as that active horizon. Within the
selected fade band, a smooth blend converges surface transmission to zero and
added atmosphere to the exact background value. At or beyond the fully-faded
point a present face and an absent face produce the same colour. Alpha effects
use the same factors; additive light receives transmission only. Clear rays
below the raised layer retain the original fade-to-black behaviour. This is a
rendered fade, not a claim that the original map engine loads every object at
all distances or that every unrelated LOD transition has been repaired.

### Remaining polygon-centre rejection

The user reported smaller remaining segmented disappearance after the finite
horizon fix. The original source contains another mismatch: its four face
families compare an average of vertex depths against the far boundary. A long,
sloping polygon can have its centre beyond that boundary while its near edge
is still visible. A per-pixel atmospheric fade cannot conceal a face that is
removed before those pixels reach the fade end.

The guarded haze integration now adjusts 35 lifted copies of those four
rejection sites (`4881D8`, `488584`, `48898A`, `4893EC`). Only when the original
centre test would reject a face, and only during an active world haze pass,
`gp_native_haze_keep_polygon` checks its nearest original vertex. It follows
either a checked pointer list or the original indexed vertex table, applying
the current model depth scale and bias in the same projected units as the far
boundary. A face entirely beyond that boundary is still rejected immediately.
A spanning face remains available to the GPU until its near portion has faded.

For a retained face the centre used by the subsequent original lighting/fade
calculation is clamped to one projected unit inside far. This keeps the original
fully-faded lighting and avoids negative visibility arithmetic. Actual vertex
positions and depth are unchanged. The new atmosphere still converges pixels
to the finite background at the selected fade end, including atmosphere mode's
black safety gap. This does not extend the configured visible distance or load
more domes. Disabled/original haze, invalid reads and post-world/cockpit phases
retain the original rejection. Initial object/tile selection and unrelated LOD
changes remain outside this narrow correction.

## Building tops and colour bands — 2026-11-07

The user's 23:35 recording showed smaller but persistent building-top segments
and visible bands in the olive atmosphere. Two independent defects remained
in the second refinement. The earlier finite-horizon explanation was correct
about the required convergence, but its live adapter supplied the wrong units.

First, the shader compared decoded projected depth with a raw map-distance
endpoint. In the observed 3200 × 2000, 16:10 camera, a raw black point of 276,736
corresponded to approximately 144,279 projected units. Waiting for 276,736 in
that projected domain left silhouettes visible when the engine culled them.
Preparation now retains the projected fade start and converts only the optional
raw atmosphere black point. Camera orientation, aspect and field of view remain
in the inverse ray matrix. At that checkpoint, INI values and the raised 60%–90% height profile were
unchanged. This is a unit correction, not an additional visibility extension.

Second, preparation at `4719D0` occurred after the early dome pass. Original
`4AA474` can call `4718AC` recursively and draw city surfaces in that earlier
branch. Those opaque pixels already occupied depth, but had never entered the
haze coverage list. A private diagnostic found such building pixels retaining
their original dark colour through the haze pass, with no captured triangle at
their screen location. Preparation now runs at `4719AF`, before both `4AB448`
and `4AA474`. The recursive non-world invocation does not replace the profile;
all these surfaces participate in the same frame's coverage collection. The
integration script migrates the complete former seam and rejects unknown or
duplicate preparation calls. It preserves the executable-hash guard and atomic
validation before writing generated sources.

The colour correction adds a deterministic spatial dither to the added haze
term. Each coloured channel varies by at most half of one RGB8 code value;
zero channels remain exactly zero, equal authored channels receive identical
noise, and the perturbation shrinks toward zero with the haze contribution.
There is no time input, so a stationary image does not sparkle. This distributes
fractional brightness between neighbouring pixels instead of presenting wide
flat bands. Video compression or display processing can still introduce bands.

The opaque pass now writes premultiplied haze colour and blends with source
factor one and destination factor one minus opacity. That lets the dither reach
the final image at its intended amplitude while retaining exactly the same
surface attenuation and bloom-emission attenuation. Transparent world effects
use the shared added-colour calculation; additive lights retain attenuation
only. Material batching now includes haze eligibility in its state comparison,
so an adjacent unfogged draw cannot inherit a fogged draw's shader mode. No
extra image, pass, depth sampling, texture lookup or animated history is added.

## Controls, failure and recovery

Haze remains controlled by Options → Graphics Setup → Haze and the original
`GPOLICE.CFG` setting. Accept with OK. Lensflare remains independently controlled
by its existing option; no new INI preference or mission file is required.
Original capability restoration remains in place. Restart the game to load the
rebuilt executable. Existing saves, native preferences and original assets were
not edited for this change.

For a diagnostic comparison, launch with `GP_HAZE_MODE=original` to use the
restored original gradient; unset the variable to return to world atmosphere.
`GP_HAZE_TRACE=1` logs the initial valid scene snapshots and subsequent region
changes. Haze OFF disables both the new atmosphere and the original gradient.
An invalid scene snapshot falls back as described above; renderer resource or
shader failure uses the existing explicit native failure path rather than
silently selecting a different graphics backend.

The initial binary and affected source snapshots are retained under
`local/world-haze-20261106/baseline/`. The immediate pre-second-refinement build
and owned source snapshots are under `local/haze-refine2-20261106/baseline/`. The
immediate pre-third-refinement build is in `local/haze-refine3-20261106/baseline/`.
Restore only owned changes when reverting;
this checkout contains unrelated work. The environment override is the narrow
way to compare appearances without replacing files or changing saved options.

## Cost, verification and remaining coverage

The coverage replay introduced in the second refinement removes multisample depth fetches and the associated
sample-frequency fullscreen work. It adds a CPU coverage copy and a compact
geometry upload; it does not repeat game transforms, texture sampling or material
submission. The usual triangle world needs two haze draws: empty sky and visible
surface coverage. Lines or polygon-offset changes can add runs. On views wholly
below the raised layer, the conservative bounds skip both draws.

The original gradient remains cheaper by design: it draws a camera overlay and
does not account for surfaces. The relevant comparison is therefore the extra
cost of actual world atmosphere, not an assertion that it is free. GPU fixtures
measure composite time separately from resolve; private copied-save runs compare
whole-game timing using `GP_HAZE_MODE=original` and the same input sequence.
These cover particular scenes/settings, not universal FPS or the entire campaign.

The earlier refinements' results below are historical. They established
performance improvements, but the later user recordings supersede any
suggestion of complete visual acceptance.

### Optimisation verification — 2026-11-07

The final compact replay is a modest overhead reduction, not a demonstrated
whole-game frame-rate improvement. [Evidence (reference)](HISTORICAL-REFERENCES.md#ref-617c7e512edf)
identifies build `b318bf0213c92042fd55650ce47c9b216e6d37d3e7657f1a08fef3c396822053`
and the preserved starting build. The final build and all 120 regression tests
pass (9.03 seconds in the private display). Position records shrink from 28 to 16 bytes
(42.9%), with unchanged float precision. The final upload packs retained indices
behind those positions and avoids another copy of the position array.

The frozen renderer and final renderer produced **162 byte-identical full RGB
frames** at 320 × 240, covering 0×/2×/4× AA. The combined 37,324,800-byte streams
have the same SHA-256. The expanded cases include the current 40%–80% profile,
altitude, bank, range, fractional edges, depth offsets, long lines and crossing
triangles, alpha/additive effects, and a profile refresh after opaque submission.
Existing dither, cutout, duplicate-face, far-building and interface cases remain.
This establishes exact output for those fixtures, not all campaign poses/drivers.

Separate-process benchmarks changed substantially during the session, including
a nominal 15% 2× gain that did not repeat. Those raw runs are retained but are
not the performance conclusion. A private comparison executable instead includes
the frozen and final haze implementations and alternates old/new/new/old frames
in one GL context. It uses identical geometry and profiles, discards 16 warm-up
frames, and records 36 four-frame comparison blocks (72 measured frames per
implementation). At 3200 × 2000 with 6,400 quads and the current height profile:

| AA | Previous mean pass | Final mean pass | Median reduction within paired blocks |
| --- | ---: | ---: | ---: |
| Off | 0.528 ms | 0.515 ms | 3.14% |
| 2× | 0.973 ms | 0.901 ms | 2.32% |
| 4× | 4.584 ms | 4.397 ms | 3.45% |

The 2× result favoured the final version in 29 of 36 blocks. Median paired
reductions are more representative than percentages calculated from the means,
which are affected by timing spikes. The lighter 16-quad fixture was essentially
unchanged. The GPU is Intel Iris Xe with Mesa 26.0.8; timings include replay
trimming/upload/compositing between timestamps, but exclude initial CPU coverage
capture, game simulation, shadows, bloom, transparent draws and window swap.
Resolve is recorded separately. These measurements do not promise faster total
frames, and absolute timings from different runs/modes should not be conflated.

Private copied-save Mission 4 flights used the same scripted route and frozen
3200 × 2000, 2× AA, 4× AF, atmosphere-distance and bloom-strength-70 profile.
After excluding the loading window, the baseline measured 19.8/24.2/25.0 FPS;
a baseline repeat measured 19.7/24.3/24.4. The final version measured
19.7/24.1/24.3. Thus no overall FPS gain was established. The captures retain the
same raised olive haze, dome lattice and building silhouette; these simulations
are input-matched, not tick-identical image comparisons. Owned native and silent
audio processes were cleaned up. User settings and saves retained their hashes.

Two discarded candidates explain the final design: separate position/index GPU
uploads measured slower flights, and a shared-shader horizon shortcut did not
establish a gameplay benefit. The final implementation uses one upload and the
original shader. No renderer quality option, dither or visibility range was
reduced to obtain the small replay saving. Other missions, Windows and other
GPU drivers remain unverified.

### Third refinement verification — building tops and banding

[The third refinement evidence (reference)](HISTORICAL-REFERENCES.md#ref-3b154deb88ed) identifies
final build `1e65f3fdd3de3a6194160cd8e26f41e7bd4180475f96003e38348a9bcf6b96e6`.
All 118 tests passed in the private display, including 0/2/4-sample GPU checks.
New regressions cover four projection scales across five draw distances, a
building-top patch converging to empty sky, dither mean and stability, unchanged
zero/equal colour channels, separate haze material batches and early preparation
before recursive dome rendering. The complete old hook migrates cleanly, while
an unknown duplicate is refused without writing any generated file.

An instrumented Mission 4 flight confirmed that previously absent coverage is
now captured: a representative building pixel at logical `(2000,1000)` changed
from `(1,1,1)` before haze to `(23,23,0)` afterward, with a matching captured
triangle. Earlier diagnostic flights left comparable distant building pixels
unchanged at `(1,1,1)` or `(2,2,2)`, with no captured triangle. These sampled
flights are not simulation-tick-identical. The readback diagnostics are removed
from the final binary and their slow frame rates are not performance evidence.

A serialized GPU comparison against the immediately preserved previous build,
using the same elevated synthetic profile, measured:

| MSAA | Previous composite | Current composite | Previous with resolve | Current with resolve |
| --- | ---: | ---: | ---: | ---: |
| 0× | 0.413 ms | 0.413 ms | 0.413 ms | 0.413 ms |
| 2× | 0.568 ms | 0.578 ms | 2.630 ms | 2.703 ms |
| 4× | 1.591 ms | 1.617 ms | 4.162 ms | 4.282 ms |

The combined dither/blending change added about 0.011 ms at the saved 2× setting
in this fixture; it was not a dither-only measurement. Each
result averages 64 warmed frames at 3200 × 2000 on Intel Iris Xe / Mesa 26.0.8.
These timestamps exclude game simulation, CPU coverage collection, shadows,
bloom, transparent draws and window swap; the last columns include resolve.
They establish a small shader cost here, not a universal whole-game FPS result.

The final non-diagnostic flight used copied Mission 4 saves at 3200 × 2000,
2× MSAA, 4× AF, nearest sampling/mips, full detail, shadow setting 4, bloom
strength 100 and atmosphere scale 1. Frames 54–63 show the distant tower's upper
silhouette blending into the backdrop during retreat, followed by disappearance.
This is a nearby controlled route, not a frame-for-frame replay of the supplied
recording. The harness completed its captures and removed its owned native and
silent-audio processes. All 13 saved-game/demo/config files in the save overlay
match their initial hashes. The live native INI's bloom strength changed from
100 to 70 externally during checks; that newer preference was left intact.

Whole-game timing was variable: the first final run measured 33.2, 35.4 and
37.1 FPS, while the final repeat measured 42.1, 46.5 and 48.2 FPS. The preserved
previous build measured 43.8, 49.8 and 53.6 FPS on the same scripted route and
frozen initial profile. Loading windows are excluded. The repeat is about
4%–10% slower than that reference; this correction should not be advertised as
a whole-game speed improvement. Correctly including the previously unfogged
surfaces adds work that the small synthetic dither comparison does not measure.
The input timing is matched, but camera/NPC states are not tick-identical and
the shared GPU's timing changed substantially between runs.

### Second refinement verification — coverage replay

[The second refinement evidence (reference)](HISTORICAL-REFERENCES.md#ref-531d39ccf73f) records
build `390344ae2e0b676b49db05d59c1fb71bfd32eb1c0cfb488ea726fe8e65adec1e`.
All 118 tests pass, including new checks for cutout holes, hidden and duplicate
coplanar faces, sloping surfaces with independent analytic colour expectations,
and nearest-vertex retention using both original face layouts. The cull fixture
also checks invalid pointers/counts and the inactive/post-world gates. Guarded
regeneration is idempotent and refuses an unknown cull seam before writing files.
The focused model/cull tests pass ASan and UBSan with leak detection disabled
because of the existing sandbox tracing limitation.

A final interleaved GPU comparison uses the same elevated profile at 3200×2000
on Intel Iris Xe / Mesa 26.0.8. Each result averages 64 warmed ON frames, with
runs serialized and no game simulation, shadows, bloom or transparent effects.
The composite includes its coverage upload; CPU recording before the timestamp
is excluded. The second pair of columns includes resolve/end-frame work, not a
window swap. GPU clock variation means earlier runs' absolute values should not
be mixed with these paired measurements.

| MSAA | Previous composite | Coverage composite | Previous with resolve | Coverage with resolve |
| --- | ---: | ---: | ---: | ---: |
| 0× | 0.13 ms | 0.41 ms | 0.13 ms | 0.41 ms |
| 2× | 3.86 ms | 0.54 ms | 4.64 ms | 1.77 ms |
| 4× | 6.38 ms | 0.98 ms | 6.97 ms | 3.08 ms |

The 2× and 4× composites are about 86% and 85% cheaper than the immediate
previous implementation. The non-MSAA path costs about 0.28 ms more in this
fixture because replay and stencil setup outweigh a cheap single-depth lookup.
This is a measured tradeoff, not a claim that every mode became faster.
Two earlier grouping experiments were discarded; they are recorded separately
and are not selectable runtime paths.

Private copied-save Mission 4 runs used this same final binary, 3200×2000,
2× MSAA, AF 4, nearest filtering, bloom 100, shadow setting 4 and atmosphere
draw-distance scale 1. The three gameplay timing windows were **39.0, 38.6 and
42.8 FPS** with world haze and **39.9, 42.9 and 45.3 FPS** with the diagnostic
vanilla gradient. Initial loading windows are excluded. These are matched input
sequences rather than tick-identical simulations, so the result establishes
bounded progress toward vanilla performance, not universal parity. The first
refinement's earlier 28–32 FPS result remains historical below.

Captures cover low flight, ascent to around 400 displayed metres, a detached
camera looking down and up, and descent. The raised atmosphere and original
olive dome colour remain. Runtime traces confirm that the new code retained
spanning faces in both pointer and indexed families. The exact flight through
the user's remaining segmentation was not reproduced, so final visual acceptance
of that route remains open. Initial object/tile selection and other LOD changes
are outside the polygon-centre correction; full campaign and real gate-flash
coverage are not claimed.

All private game/audio processes were cleaned up after the bounded runs. The
14 protected user save/settings files match their starting hashes. No AA,
resolution, shadow, bloom or draw-distance preference was changed. Restart the
normal game to load the rebuilt binary.

### First refinement verification — historical depth-reading pass

All 118 tests passed after the renderer changes. The final strengthened boundary
fixture also passes immediately before and after culling at three distance
ranges and 0×/2×/4× AA. Scene tests cover five live distance ranges up to
8,388,608 raw units, including an earlier atmosphere-mode black point and stale
range rejection. Independent numerical integrals and 100 conservative screen
bound cases pass under ASan/UBSan (sandbox leak detection disabled). The forced
sample-mask compatibility route passes on the Intel driver too; this does not
constitute a separate GL 3.3 hardware or Windows test.

The following GPU composite timings use 3200×2000 on the checked Intel Iris Xe
Mesa driver. The identical-profile columns isolate the rendering optimisation;
the elevated-profile column also includes the requested new shape, finite range
and reduced work bounds. These synthetic opaque fixtures exclude simulation,
shadows, bloom and transparent effects. Each ON result averages 64 warmed frames.

| MSAA | Previous pass | Optimised, identical profile | Reduction | New elevated profile |
| --- | ---: | ---: | ---: | ---: |
| 0× | 2.63 ms | 0.66 ms | 75% | 0.27 ms |
| 2× | 16.60 ms | 7.50 ms | 55% | 5.12 ms |
| 4× | 30.56 ms | 11.66 ms | 62% | 7.16 ms |

Private copied-save Mission 4 runs used the same 3200×2000, 2× MSAA, AF 4,
nearest filtering, bloom 100, shadow setting 4 and atmosphere draw-distance
scale 1. In the ascent/free-camera sequence, gameplay timing windows improved
from 21.9–22.3 FPS to 28.2–31.6 FPS. Traffic and simulation were not tick-identical,
so this is a bounded live comparison, not a universal FPS promise. The current
trace reads a dome base of 157,286, full density at 235,930 and a fade band of
248,353–276,736 raw units. Low flight, ascent to about 400 displayed metres,
detached pitch changes and descent were captured. The elevated profile retains
colour near the roof while clearing the lower flight area. The exact user's
flight through the distant segmentation was not replayed; the colour-continuity
regression established one boundary mechanism. The later centre-rejection fix
above addresses an additional source mechanism.

All private game and audio processes were cleaned up. Original assets and the
14 preserved settings/save files retain their starting hashes. The tested and
installed executable is identified in the evidence. Other INI ranges are covered
by source/model/GPU checks, not complete mission playthroughs. Broad campaign,
real gate-flash and other-driver acceptance remain open.

### Earlier implementation checks

The complete 118-test suite passed on the private GPU display. The focused
model also passed ASan/UBSan with leak detection disabled because LeakSanitizer
cannot operate under this sandbox's tracing; that initial failure is retained.
Integration reapplication reports zero pending changes.

[Validation evidence (reference)](HISTORICAL-REFERENCES.md#ref-a84f787e9561) records exact build
identities, tests, private captures and settings preservation. The focused model
checks compare 2,000 analytic integrals with independent numerical quadrature,
exercise scene ownership and unloading, and enforce increasing density with
height. GPU fixtures cover red/olive/cyan, upward density, camera orientation,
independent MSAA silhouettes, alpha/additive effects, legacy-draw suppression,
white overlay and interface isolation at 0×, 2× and 4× samples. Source checks
verify the setup seam, all horizon scopes and shadow/haze/effect/bloom ordering.

Private silent Mission 4 captures at 3200×2000 with 2× MSAA verify the corrected upper colour,
look-down/look-up behaviour and altitude changes with copied saves. The early
free-camera toggle did not detach in this final run, so its captures establish
cockpit flight behaviour rather than detached-camera acceptance. The final
executable differs from that capture build only through subsequent comments and
regression-test edits; it passed the complete suite. All 14 saved-profile and
INI files in the preservation manifest retain their original hashes. Earlier
lower-profile captures and their tests are retained as superseded evidence,
not final visual acceptance. Original-gradient comparison captures are retained
separately. No claim is made that every mission, red/cyan dome, real gate flash,
tunnel interior, or Windows/GPU driver has been visually tested. There is no
per-dome authoring requirement in the implementation, but shared density tuning
across the complete campaign remains a visual acceptance task.
