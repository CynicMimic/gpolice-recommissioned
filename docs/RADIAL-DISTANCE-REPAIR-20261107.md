# Remaining distance cutoffs and precision — 2026-11-07

The second supplied recording shows segmented disappearance and a remaining
change in visible distance while turning. This repair follows the first
[player-centred distance implementation](PLAYER-DISTANCE-20261107.md). The visible
sphere now keeps the configured radius at steep pitch as well as shallow pitch,
and distance fading uses the precise projected distance already submitted with
each surface. Atmospheric haze shares this calculation. Original, Atmospheric
and Off remain distinct colour modes; all three retain radial distance fading.

## Why a radial shader was insufficient

The original camera setup stores configured fade and far distances at `53DFE8`
and `53DFD4`, in raw world units. During world setup, routine `49279C` copies those
values to `53DFF0/4` and can add a camera-pitch allowance for city submission.
Routine `4AA474` renders the dome using the unadjusted configured values instead.
The first radial adapter read the adjusted city values. It therefore enlarged
its visible sphere when pitching, and its atmosphere-black-point check stopped
matching the configured range. Dome panels could disappear while still bright.

The private Mission 4 baseline reproduced this at pitch -0.8 radians (about
46 degrees upward). With the current Further scale of 1%, configured fade/far
were 248,352/296,736 world units and the intended fully faded radius was 276,736.
The city allowance changed fade/far to about 310,454/368,393. The old visible
fade began beyond the dome's 296,736-unit culling limit. This is a mismatch
between two real source paths, not a change in player position.

`gp_native_haze_prepare` now reads the configured raw values directly. Its
existing validated scene/player/camera snapshot and atmosphere-black-point
selection remain. The original city allowance can still conservatively submit
extra geometry, but that geometry has already faded by the fixed visible radius.
No original range globals, model dimensions, tile lists, traffic state or
simulation coordinates are changed. The earlier spanning-face retention and
suppression of original per-face darkening remain in place.

During diagnosis, a projected roof strip initially appeared absent inside the
radius. Reading the actual region bounds established that it was beyond the
roof's physical edge: this dome ends at world Z = 2,228,224. That speculative
coverage result is excluded from acceptance. Temporary geometry/rejection
instrumentation was removed; the original generated files were checked against
the pre-task copies. This repair does not enlarge the authored dome.

## Distance precision and shared haze

The first shader recovered view distance from `gl_FragCoord.z`, which has already
lost precision through the projection and depth representation. In the real
2^31-unit renderer depth domain, the maximum unlocked distance has a narrow
20,000-world-unit fade band. An added GPU regression reproduced a severe error:
a fixed patch expected to retain about 221/255 green intensity rendered black.
Changing viewing angle changed the projection error as well as perspective.
This long-range failure is separate evidence from the user's current short-range
recording; it is not claimed as the principal cause of that recording.

The renderer already supplies reciprocal clip W for perspective-correct texture
mapping. `GP_HAZE_GLSL` now uses `16 / gl_FragCoord.w` to obtain camera-projected
world distance before applying the inverse camera matrix. The factor 16 converts
the native renderer's world/16 depth domain to raw world units. It adds camera
minus player and measures the resulting world displacement, as before.

Opaque coverage replay and transparent/additive world draws use that same
calculation. Empty background is explicitly identified with zero reciprocal W;
it uses the far background distance, then the existing ray/sphere intersection
limits atmosphere to the visible sphere. Original depth values, depth tests,
depth-equal replay, stencil coverage, textures, shadows and interface exclusion
remain unchanged. There is no new render target, readback, per-pixel storage or
additional drawing pass.

## Controls, failure behaviour and maintenance

No settings migration or new control is needed. Draw distance still comes from
Graphics Setup, and Haze selects Off, On (Original), or On (Atmospheric). The
current user INI and save files are preserved. Restart the normal game to load
the rebuilt executable. `GP_HAZE_MODE=original` remains the diagnostic fallback
for the complete old original gradient/face-fade path, rather than the menu's
On (Original) colour mode.

Invalid scene, player, projection or configured range leaves the adapter inactive
for that world pass. The raw configured far bound remains 8,388,608 world units.
The CPU still performs original camera-frustum, near-plane, model and loaded-region
selection. Very distant detached cameras, region transitions, every mission,
other GPUs and Windows are not newly certified by this repair.

The current implementation is in `src/render/native_haze.c`, `haze_shader.h`,
`haze_pass.inc` and `native_render.c`. The first file owns the validated range
snapshot; the shared shader owns distance/atmosphere arithmetic; the two callers
supply surface or background reciprocal W. The existing integration script and
generated source seams need no changes for this repair.

## Validation

All 123 CTests pass in the private GPU environment. The adapter regression varies
151 original pitch allowances while asserting unchanged configured fade and
atmosphere-black radii. Existing range/scene/invalid-data and Off/Original/
Atmospheric mode tests remain. GPU comparisons use the actual large depth domain,
two distance ranges, nine yaw/pitch/bank/projection poses, haze on/off and opaque,
alpha and additive materials. They pass at 0, 2 and 4 MSAA samples. The new
maximum-distance case fails on the prior shader and passes on this shader.

Private gameplay uses copied saves and settings, an offscreen 3200×2000 display,
120 Hz compositor and hardware-free silent audio. It freezes simulation with T,
uses F2, and verifies the owned executable and camera state before moving only
that private camera. The current frozen profile uses FOV 80, SMAA, bilinear-sharp
filtering, shadows 2 and bloom off. Original haze is used for the paired FPS
comparison; a separate Atmospheric run verifies the coloured effect. This
supersedes the older report's MSAA-2 profile for these measurements only.

The raw results, screenshots, diagnostic failures and protected-file hashes are
under `local/radial-culling-20261107/`; the concise machine-readable record is
[evidence/radial-distance-repair-20261107.json (reference)](HISTORICAL-REFERENCES.md#ref-56b809afc3ae).
Frame-rate measurements count presented frames after a two-second settling
period for approximately 5.5 seconds per view. Screenshots occur after each
measurement. Separate mission starts do not freeze at identical simulation ticks;
player altitude, traffic and host load can differ, and are recorded as limits.

## Live result and framerate comparison

The repeated baseline (`before-steep-2`) reports visible fade endpoints
310,453.531/368,393 for all three upward views and 248,351.859/276,736 for the
downward view. The corrected executable (`after-steep-2`) reports exactly
248,352/276,736 in all four views. The player remains stationary within each
run. These are reads of the actual renderer snapshot, not values inferred from
the settings menu. Captures confirm the dome and city are rendered, and the
corrected distant roof fades toward its boundary. The exact moving viewpoint
from the supplied recording was not reconstructed; this establishes the
reproduced pitch/range mismatch and its correction, not every possible culling
case in that video or the campaign.

The separate `atmospheric-verified` run also keeps 248,352/276,736 in all four
views. Its live trace confirms nonzero density of 1/262,144, and the inspected
roof capture shows the authored yellow-green atmosphere with distance fading.
This checks the new haze mode on the corrected executable. The first attempted
Atmospheric run (`atmospheric-final`) accidentally retained Original in its
copied INI and is excluded from this acceptance; the verified rerun uses
`atmospheric-verified.ini`. Both copies are separate from the live user settings.

The following comparison uses the same frozen Original-haze settings and
absolute camera position, with no test suite or build running concurrently.
The upward views use pitch -0.8 radians and yaw 0, +0.55 and -0.55 radians;
the downward view uses pitch +0.8 and yaw 0. Each interval lasts about 5.5 seconds.

| View | Previous FPS | Corrected FPS |
| --- | ---: | ---: |
| Up, centre | 48.54 | 47.13 |
| Up, right | 47.97 | 47.12 |
| Up, left | 48.52 | 47.84 |
| Down, centre | 40.52 | 40.01 |
| Total frames / total measured time | **46.39** | **45.53** |

The measured change is -0.86 FPS (-1.86%). This is a bounded whole-game
comparison, not an isolated shader timing or proof of a repeatable regression.
The simulation anchors differ by 2,371 vertical world units between runs, and
traffic and host load are not identical. An earlier pair measured 45.61/46.97
FPS, but a test-target build overlapped part of its baseline measurement; it is
retained as diagnostic history and excluded from the primary comparison.

The final executable SHA-256 is
`e16ea57b1eed15de601c48077d59bfcec36e9eb3942027ba32665fed42e98d5b`;
the previous executable is
`de1e7319fa1df1f5fffc8d8831f686dd8eb6220b74f5ab8d24e30ac36734e623`.
All 14 protected live save/settings files retain their original hashes.
The repeated baseline's private compositor returned -6 during forced cleanup;
its game child and all owned audio process groups were confirmed gone. The
corrected comparison cleaned up with compositor status 0 and no remaining
native/audio children. The verified Atmospheric run likewise cleaned up with
status 0 and no remaining native/audio children. The GPU was Intel Iris Xe
(RPL-P), OpenGL 4.6 with Mesa 26.0.8-1ubuntu0.3.

## Recovery

`local/radial-culling-20261107/baseline/` contains the exact earlier executable,
INI and owned source snapshots. Restore only the four implementation files
named above and the two corresponding test files from that snapshot, then
rebuild, to reverse this repair. The preserved baseline executable has its own
asset link for isolated comparison. Keep newer settings/saves and unrelated
work; do not reset the repository. Older private runs and earlier feature
measurements remain historical evidence, not acceptance of this build.
