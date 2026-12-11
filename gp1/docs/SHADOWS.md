# Native vehicle shadows

**10 December 2026 · Shadows inside the cockpit.** At Medium and above (`[Shadows] Setting` 3–5), a craft or vehicle above you now shades the inside of your cockpit too, at the size its shadow would have on your craft's real hull. The cockpit's screens and indicator lamps are never darkened, and they now glow in the interface bloom. The legacy renderer needs a stencil buffer, which the game requests at launch when Shadows is Medium or above; without one only the cockpit part is skipped, with a log line. [How it works, settings and checks](#cockpit-shadows) · [Screen glow](SELECTIVE-BLOOM.md#cockpit-screens-and-lamps--10-december-2026)

**10 December 2026 · Soft shadows retired.** Shadows always have hard edges. The experimental GPU edge feather was unfinished and has been abandoned: hard shadows suit G-Police's look and its technical limits better. `[Shadows] SoftnessPixels` is ignored unless the hidden flag `EnableAbandonedSoftShadows=true` is also set. [How it works and how to turn it back on](#retired-soft-shadows) · [Review and reasoning (reference)](HISTORICAL-REFERENCES.md#ref-a93294690852)

**10 December 2026 · Fewer OpenGL calls for shadows.** Pictures are unchanged. Within each group of vehicles, the stencil renderer now runs one phase at a time for the whole group, so programs and state are set once per phase rather than once per vehicle. Receiver capture, which serves both shadow backends, unprojects two vertices at a time and writes a record only for triangles it keeps. Both are byte-identical to the previous code on NVIDIA (x86-64, i686) and Mesa llvmpipe. An OpenGL 4 submission, with one instanced draw for up to 16 vehicles, drew the same pictures but was slower. The user rejected it, and it is not in the game. [Method, checks and measurements](SHADOW-GPU-20261210.md)

**9 December 2026 · Faster lookups with High traffic.** The registry of models that can cast shadows, the per-frame caster table and the stencil-footprint cache are now found through hash indexes instead of linear scans, and the footprint cache holds 512 poses instead of 128. At the Medium tier, civilian traffic is rejected before its source is read and its transform refreshed, rather than after. Every lookup returns what the scan returned, so the same shadows are drawn. `GP_CASTER_INDEX=0` restores the scans and the late rejection for comparison. [Measurements, changes and picture check](TRAFFIC-PERFORMANCE-20261209.md)

**8 December 2026 · Batched vehicle shadows (stage 3).** GPU stencil shadows are drawn for the whole frame in one renderer call. Every receiving surface is uploaded once and the camera and state are set once. Vehicles whose screen rectangles do not touch are drawn as a group, so the mask, edge-filter and scene framebuffers are bound once per group instead of once per vehicle. Overlapping vehicles keep their order in separate groups and still darken twice. Colour, depth, stencil and post-shadow GL state matched stage 2 byte for byte on x86-64 and i686, at hard, six-pixel and five other radii, at 0, 2 and 4 samples, and on Mesa llvmpipe. `GP_SHADOW_BATCH=0` draws one vehicle per group for comparison. [Method, comparisons and timings](SHADOW-BATCHING-20261208.md)

**Controls update, 8 November 2026.** The native game now uses [Mouse and keyboard and Gamepad setup](CONTROL-SETUP.md). Debug shortcuts start unassigned. Key names and menu instructions below describe the earlier bindings used for the recorded feature checks.

## Stencil batch clears and flat receiver bounds — 8 November 2026

For mixed-height and sloped receivers, the GPU counts shadow-volume crossings in the low seven stencil bits and retains their union in the high bit. The per-caster clear zeros all eight bits. After each bounded batch, the existing full-screen triangle selects exactly the samples with nonzero counts. It now writes the full byte at those samples. Adding coverage writes `0x80`, and subtracting a blocker writes zero. Both operations reset the winding count. At zero-count samples the stencil test keeps the existing union bit. Each batch therefore starts with zero counts, including after overlaps or when a caster needs multiple batches. This removes a separate masked clear for every mesh and blocker batch without changing geometry, depth rules, filtering or order. The change applies to the mixed-height receivers measured at the Mission 4 spawn.

A large road or floor triangle can cover most of the viewport, even when a vehicle projects a small shadow onto it. The stencil renderer previously used the full receiver rectangle for its per-caster clear, mask and filter work. On an exactly horizontal receiver it now intersects this rectangle with the projected bounds of the caster at the receiving height. It uses the existing rotated and scaled world X/Z bounds for the actual caster pose, including articulated fragments. Eight corners of a padded box bound the perspective ratios, and the existing filter radius expands the final scissor in physical pixels. Uncertain projections near the camera or beyond the bounded coordinate range keep the full receiver rectangle. Sloped or mixed-height receivers retain the original scissor and use the batch handling above.

Caster selection, alpha, filter kernels, depth comparisons and MSAA resolve retain their original behavior. The saved profile uses hard shadows. The private comparison also exercised six-pixel feathering. Baseline and optimized images matched byte for byte on the 36-caster flat and moving/sloped fixtures at single sampling, 2× and 4× MSAA, in both modes. [Performance, evidence and rollback](TRAFFIC-SHADOW-4K-20261108.md)

In the 4K Mission 4 comparison, both implementations drew over identical frozen world frames. On High they changed the same 9,884 pixels, and shadow submission fell from 0.562 to 0.427 ms on the GPU timeline. On Extreme the 4,120 affected pixels also matched, with submission moving from 0.185 to 0.174 ms. Each preset supplied three original and three optimized full-frame RGBA hashes. The matched-input tests and the separate whole-frame benchmark used independent mission loads. [Exact window times and frame hashes (public measurements)](measurements/traffic-shadow-4k-20261108.json)

The native Linux renderer now uses **GPU stencil shadows** by default. The CPU
still identifies vehicles and nearby receiving surfaces; the GPU transforms the
source mesh, determines shadow coverage, removes coverage below higher surfaces
and composites the result. The earlier CPU implementation remains selectable for
comparison. Hard edges are the normal appearance. Soft edges remain an
experimental/debug option through an INI radius from 1 to 512 pixels; zero
selects hard shadows. The [offscreen orientation correction](SHADOW-ORIENTATION-20261103.md)
keeps nearby vehicles turning even when only their shadows are visible.
[Custom widths](SHADOW-WIDTHS-20261103.md) and
[the first feather report](SHADOW-FEATHER-20261103.md)
records the original six-pixel update; [the earlier GPU report](SHADOW-GPU-20261102.md) preserves
the hard-shadow checkpoint's measurements and validation.
Earlier C060 and dated reports describe their own builds. The retired Wine/DLL
experiments remain read-only references.

## Shadows before world effects — 2026-11-05

The user supplied a view of a bright explosion covered by dark shadow shapes.
The old renderer submitted the stencil composite after all world packets,
including transparent explosions, smoke and exhaust. Since those effects do
not write depth, the composite could still find the road or vehicle depth
underneath and darken the already-painted effect. The corrected order is
**solid world geometry → stencil shadows → blended world effects → cockpit/HUD**.
Effects retain their own relative submission order and still test against solid
world depth; moving them after shadows does not make them visible through walls.

The original world queue interleaves meshes and effects, so moving its shadow
callback earlier would lose later receiving surfaces and casters. Instead,
`gp_native_shadow_live_frame_begin` opens a renderer-owned effects queue only
for enabled enhanced GPU shadows. In `native_render.c`, validated depth-tested,
blended packets without depth writes are copied into that queue, excluding
surface decals. Solid and keyed opaque packets continue drawing and supplying
receivers. The existing world-complete callback submits all stencil casters,
then `gp_render_world_effects_end` replays the saved packets before switching to
the cockpit depth layer. This applies to alpha transparency and both additive
blend modes without changing original effect art, animation or gameplay.

[world_effects.inc](../src/render/world_effects.inc) owns a growing, reusable CPU
buffer containing copied vertices, indices, material, texture handle and fog
state. Replay uses the existing GPU submission and optional smoke path; it
preserves packet order across ordinary stream-capacity flushes. Submission
statistics count each packet once. Storage is freed with the GL context.
Allocation failure reports a renderer error instead of silently dropping effects
or reverting to the incorrect order. Referenced textures cannot be updated or
released before replay; these operations fail explicitly rather than changing
an already queued effect. End-of-frame also drains the queue if the ordinary
world-complete boundary was skipped, preventing stale effects in the next frame.

There is no new setting. F4 and shadow settings keep their existing meaning;
disabled shadows, vanilla mode and the diagnostic CPU backend retain their
existing submission path. The change adds CPU packet-copy/storage work; no
whole-game performance improvement is claimed. Windows remains untested.

The GPU regression compares an interleaved scene against an independently
ordered solid/shadow/effect scene, pixel for pixel. It also establishes that the
old effect/shadow order differs, checks late solid occlusion, preserves two
different effect blend modes, overwrites submitted stack vertices, queues 2,100
extra transparent packets across stream limits, and rejects premature texture
mutation/release. All six hard/soft combinations at 0/2/4 MSAA passed on the
private Intel GPU display. The live dispatcher fixture checks that effects stay
queued through the stencil callback. See [dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-4f08bac6993f)
for build identity and detailed results. The final build passed all 114 CTests.
Private Mission 2 runs covered normal flight, F4 off/on, cannon firing and an EPP
shot, confirmed by ammunition counters, with no shadow/effects renderer errors.
Both runs cleaned up their owned game/compositor/audio processes. All 11 normal
save files and the live INI remained byte-identical. Captures show ordinary scene
rendering, but the exact supplied explosion overlap was not recreated; its
ordering mechanism is covered by the GPU comparison rather than a matching
combat screenshot.

The pre-change executable and exact modified-file snapshots are retained under
`local/shadow-effect-order-20261105/baseline/`. For an immediate executable-only
rollback, exit the game and restore that `build/gpolice-native`; preserve the
current INI. Source rollback must reverse only this section's queue additions
and matching tests, or restore the saved files only if no later edits exist.
Delete the new `world_effects.inc` only when restoring its callers, then rebuild.

<a id="retired-soft-shadows"></a>

## Retired soft shadows (10 December 2026)

**What changed.** Players always get hard shadow edges. The [GPU edge feather](#adjustable-gpu-edge-feather--2026-11-03) was never finished: it was experimental, INI-only and off by default. It has now been abandoned, and it stays in the code behind a hidden INI flag. The user made the decision on 10 December 2026 for both games, after a visual review of the same algorithm in Weapons of Justice.

**Why.** Hard shadows suit G-Police's look and its technical limits better:

* G-Police has no real light sources. Vehicle shadows are drop shadows, projected straight down to show where a craft is and what shape it has, and a crisp outline at full strength does that best.
* The feather blurs the finished stencil mask by a fixed number of screen pixels (σ = radius ÷ 3) and darkens only inside the hard outline, so that no halo crosses onto another surface. The outline therefore stays hard, only fainter. Thin parts and distant shadows fade, the result depends on camera distance and resolution rather than the craft's height, and every shadow costs extra full-resolution passes.
* A real soft edge would need a different design, and a drop-shadow convention gains nothing from it.

The measurements and the full reasoning are in the [Weapons of Justice review (reference)](HISTORICAL-REFERENCES.md#ref-a93294690852). That game's feather was adapted from this one and behaves the same.

**Turning it back on.** Add both lines to `[Shadows]` in the INI the game reads, normally `build/GPoliceNative.ini`:

```ini
[Shadows]
EnableAbandonedSoftShadows = true
SoftnessPixels = 6
```

`SoftnessPixels` accepts 0–512 physical pixels; 0 is hard. It works only with the native OpenGL 3.2 stencil backend, as before. `GP_SHADOW_FEATHER=0` still forces hard edges. Players built before this change do not know the flag: they reject the whole file with `unknown option [Shadows] EnableAbandonedSoftShadows`. The feature is unsupported and may be removed.

**How the lock works.** Both keys are in [`config_schema.inc`](../src/config_schema.inc) with status 2, so the startup configuration report labels them `retired`. The schema is strict, which is why the flag must be a real key: an unknown option makes the file fail to load. Neither key is in [`config/GPoliceNative.ini`](../config/GPoliceNative.ini) or [`config/GPoliceLegacy.ini`](../config/GPoliceLegacy.ini). A live file that still has `SoftnessPixels` loads as before. Graphics Setup saves only the keys it changes and has no softness control, so it never adds, removes or rewrites either key. `gp_config_shadow_softness` in [`config.c`](../src/config.c) returns `SoftnessPixels` when the flag is `true` and 0 otherwise. [`main.c`](../src/main.c) uses it in two places:

* when it fills `gp_render_options` for `gp_render_configure` at startup;
* when Graphics Setup applies new settings through `gp_render_update`.

The renderer, its feather shaders and the stencil test fixtures, which set `gp_render_options.shadow_softness` themselves, are unchanged. With radius 0 the renderer skips all feather storage and passes, exactly as `SoftnessPixels=0` always did.

**Messages.** At startup a radius without the flag logs:

`[native-render] [Shadows] SoftnessPixels=6 ignored: soft shadows were retired on 10 December 2026 and need [Shadows] EnableAbandonedSoftShadows=true (docs/SHADOWS.md#retired-soft-shadows)`

With both set, the log says the unfinished feature is unlocked and unsupported. The `soft` mode of [`scripts/bench_shadows.py`](../scripts/bench_shadows.py) adds the flag to its private INI.

**Verification.** See [the development log](DEVELOPMENT.md#soft-shadows-retired).

<a id="cockpit-shadows"></a>

## Cockpit shadows (10 December 2026)

Requested by the user on 10 December 2026 for both games: at Medium and above, shadows also fall inside the cockpit when the player flies below another craft, at their correct size relative to the world; the cockpit's screens and lights stay lit and glow. The sequel's implementation came first, and this one follows it operation for operation ([WOJ cockpit shadows (reference)](HISTORICAL-REFERENCES.md#ref-5d5dd419d36e)).

### What the player sees

At **Medium**, **High** and **Extreme** (`[Shadows] Setting` 3, 4 and 5), the shadow of any caster above the player also falls on the inside of the cockpit: the dashboard, side panels, sills and canopy struts. It has the opacity and distance fade of the same caster's shadow on the ground, and it follows the same straight-down convention as every G-Police shadow, because the game has no light sources. As a craft passes over, its shadow crosses the cockpit at the size it would have on the hull of the Havoc or Venom being flown.

* The player's own craft never shades its cockpit.
* A roof, bridge or other craft between the cockpit and the caster catches the shadow first, as it does in the world.
* Screens and indicator lamps keep their lit texels (text, graphs, symbols and lamps) at full colour, and they glow in the interface bloom ([selective bloom](SELECTIVE-BLOOM.md#cockpit-screens-and-lamps--10-december-2026)). The dark glass around them and the panels take the shadow.
* Off, Original and Low (Setting 0–2) draw no cockpit shadows. The free camera hides the cockpit, so there is nothing to shade.

### Settings and renderers

There is no new key. `[Shadows] Setting` 3–5 turns cockpit shadows on with the other Medium-and-above casters. `OpacityPercent` and `DrawDistancePercent` apply exactly as they do to world shadows. The session shadow toggle hides them with the rest.

| Renderer | Requirement | Without it |
| --- | --- | --- |
| OpenGL 3.2 (`[Native] Renderer = opengl`) | None: the scene's depth-stencil target always has 8 stencil bits. The pass uses bit `0x80`, after the world shadows have finished with the stencil. | — |
| Legacy fixed function | A stencil buffer in the window. At launch the game asks SDL for 8 stencil bits when `[Shadows] Setting` is 3 or more (the legacy atmospheric effects already request them). The pass uses the highest bit available. | The cockpit pass is skipped and logged once: `[shadows] cockpit shadows unavailable: the legacy window has no stencil buffer …; world shadows unchanged`. The log says whether the driver supplied none or Shadows was below Medium at launch. Restart after raising Shadows to Medium to add the buffer. |

World shadows on the legacy renderer (the CPU projector) do not use the stencil, so a missing stencil buffer costs only the cockpit part. That is why the menu does not grey out Medium, High or Extreme there: those tiers still select their world casters, and the run-time fallback is the picture a system without a stencil buffer would get. This follows the [optimisation and graphics-feature rule](DEVELOPMENT.md#optimisation-rule): the pass never runs where it cannot execute, and the reason is logged.

| Diagnostic | Meaning |
| --- | --- |
| `GP_COCKPIT_SHADOWS=0` or `off` | Turns the cockpit pass off for a launch, for comparison. World shadows are unchanged. Read once when shadows are configured. |
| `GP_SHADOW_TRACE=1` | Adds `[cockpit-shadows] frame=… casters=… near=… faces=… shades=… pieces=… runs=… draws=… box=…` for the first four cockpit frames and every 120th. `casters` counts this frame's casters other than the player, `near` those within the cockpit's reach, and `box` is the drawn cockpit's extent in the camera's axes (x right, y up, z ahead) before the world scale. |
| `GP_BLOOM_TRACE=1` | Adds a `[cockpit-lit]` line for each registered screen or lamp image. |

### The cockpit's size in the world

The engine draws the interior as a world-placed model about 5.8 times larger than the craft it sits in (its centre resource uses scale 539 where 256 is life size, and the other pieces are scaled to match). Unprojected as drawn, the cockpit would reach about 7,900 world units ahead of the eye, so a shadow on it would look several times too small. Like the sequel, the pass divides the cockpit's eye-relative positions by its **world scale**. The picture does not change, because scaling about the eye preserves every screen position, but the shadow lands where it would on a life-size cockpit.

The scale follows the sequel's rule: the drawn cockpit's half-width over the exterior cabin's.

* The original interior spans x −2,186.9 to 2,182.7 in the camera's axes (half-width 2,184.8), measured with `GP_SHADOW_TRACE=1` and `GP_COCKPIT_EXTENSION=0` in Mission 1. The widescreen braces of the [cockpit extension](COCKPIT-COMPLETION.md) reach ±2,334.8 and are left out, so the scale does not depend on that option.
* The exterior cabins in [models.h (reference)](HISTORICAL-REFERENCES.md#ref-71178b8241f2) span ±373.80 (Havoc) and ±374.06 (Venom), the fuselage vertices either side of the centre line. The sequel's Havoc cabin is 374 in the same units.
* The scales are 2,184.8 / 373.80 = 5.845 (Havoc) and 2,184.8 / 374.06 = 5.841 (Venom). `native_shadow_live.c` selects them when it identifies the player's craft for its own shadow.

### Frame flow and source files

1. **Seam.** [integrate_native_shadows.py](../scripts/integrate_native_shadows.py) brackets the original cockpit call (`450400` at `458A85`, 36 lifted copies in `generated/recomp_0050.c`) with `gp_native_shadow_live_cockpit_begin()` and `gp_native_shadow_live_cockpit_finish()`, around the camera tools' free-camera guard. The world is complete by then (`458A44`), so the world shadows have finished. Both hooks use the `arguments` convention in the [register handoff inventory](../evidence/lifted-native-handoffs.json): they take no guest registers and call no original code.
2. **Capture.** `begin()` starts a capture when shadows are enhanced, Setting is 3 or more, the world is complete, the camera is known and the renderer has a stencil bit. It also needs a caster within reach: `gp_vehicle_shadows_cockpit_near` in [vehicle_shadows.c](../src/render/shadows/vehicle_shadows.c) looks for a caster other than the player whose ceiling is above 2,048 world units below the eye and whose footprint reaches within 2,048 units of it along x and z. Every cockpit point lies within 1,920 world units of the eye: the drawn cockpit spans x ±2,334.8, y −7,569.1 to 3,426.7 and z 1,021.0 to 7,933.4 in the camera's axes, at most 11,212 units from the eye, divided by the Venom's scale, the smaller. So a frame with no such caster would draw no cockpit shadow, and it skips the capture and the rest of the pass. The sequel makes the same test, with a reach measured from each of its five cockpits instead of a fixed one, because three of them reach farther than 2,048 units ([its guide (reference)](HISTORICAL-REFERENCES.md#ref-5d5dd419d36e)). If a captured cockpit ever reaches farther, the log reads `[native-shadow] cockpit reaches … world units from the eye, beyond 2048; capturing it every frame for this session`, and the test is off until restart. Until `finish()`, [engine_live_material.c](../src/render/engine_live_material.c) passes every opaque (blend off) projected draw of the cockpit layer (depth layer 2, no HUD primitive) to an observer, and [cockpit_extension.c](../src/cockpit_extension.c) passes its fills. [cockpit_shadows.c](../src/render/shadows/cockpit_shadows.c) keeps the screen triangles in drawing order, with each one's texture, cutout flag and whether its image has a lit mask.
3. **Casters.** `finish()` reads the camera. [vehicle_shadows.c](../src/render/shadows/vehicle_shadows.c) lists this frame's casters other than the player and its attached parts, each with its source mesh, pose, ceiling and distance-faded opacity: the same values the world pass uses.
4. **Geometry.** `cockpit_shadows.c` unprojects each cockpit triangle, divides by the world scale and keeps it relative to the eye. For each caster whose footprint reaches the cockpit, it builds a vertical column under each caster triangle and clips each face at the caster's ceiling. World triangles between the cockpit and the ceiling are subtracted. They come from [native_shadow_surfaces.c](../src/render/shadows/native_shadow_surfaces.c), without the caster or the player. The part of each face inside each column is projected back, at the cockpit's drawn scale. Wholly outside a column side, a fragment is skipped; wholly inside all three sides, it is kept unclipped, which is exactly what clipping would return.
5. **Drawing.** [cockpit_shadow_render.inc](../src/render/shadows/cockpit_shadow_render.inc) draws each caster's shade in turn. The cockpit was drawn in painter order without depth, so the faces are replayed in that order from the first shaded one. Each face clears the stencil bit where it was drawn, then marks its own shaded pieces. A face that cannot overlap any piece marked so far on screen joins the current run. One that overlaps starts a new run, so each run's clears precede its marks exactly as drawing the faces one by one would. Two outlines are apart only when an edge leaves a sixteenth-of-a-pixel gap. A rectangle then darkens every marked pixel once by the caster's opacity and clears the bit. Only the colour target is darkened, never the bloom emission target, as in the world composite.
6. **Lit and cutout texels.** A piece on a screen or lamp image skips its lit texels. The 3.2 renderer discards them in the mark program with an `R8` mask. The legacy renderer alpha-tests a padded `ALPHA8` mask with `LESS 0.5`. A colour-keyed (cutout) face skips its transparent texels in both its clear and its marks.
7. **State.** Afterwards the stencil test is off, the colour and stencil masks are restored and the scene program is bound again. The next draw reapplies its whole material. The 3.2 path uses the scene program's invariant position expression, and the legacy path uses `legacy_draw`'s `Vertex4f` arithmetic, so a replayed face covers exactly the pixels it painted.

A failure (memory, or a renderer error) logs `[native-shadow] cockpit shadows: …; cockpit shadows disabled for this session, world shadows unchanged` and stops only the cockpit pass for the rest of the session.

### Checks

* **Pixel fixture** `cockpit-shadows-test` ([tests/cockpit_shadows.c](../tests/cockpit_shadows.c)), run with a display. The cases:
  * the part of a dashboard under a caster's column darkens to the expected value and the rest is unchanged;
  * a world scale of 1.25 moves the shadow's edge to the scaled position;
  * a later panel outside the column keeps its colour over the shaded area;
  * a screen's lit half stays lit;
  * a roof between the caster and the cockpit catches the shadow;
  * a later interface draw inherits no stencil, mask or blend state.

  It runs on the 3.2 renderer and the legacy renderer at 0, 2 and 4 samples, and on the legacy renderer without a stencil buffer (`GP_TEST_LEGACY=nostencil`), where the cockpit must be untouched. All runs passed on x86-64 and i686, 10 December 2026. With MSAA the legacy window's edge pixels follow NVIDIA's gamma-correct resolve, so the fixture requires only that they darken.
* **Game.** Mission 1 flights and the timing results are in the [development record](DEVELOPMENT.md#cockpit-shadows).

### Limitations

* No caster passes over the cockpit on the standard Mission 1 routes. The in-game picture was checked with a private probe build that placed a caster above the eye; the probe is not in the game.
* The same original call also draws the strafe scope. Its faces are captured like the cockpit's; this has not been looked at in play (untested lead).
* Only bright, coloured texels count as lit, as in the sequel. Dark screen glass takes the shadow.

## Behaviour, controls and scope

The player, allies, enemies and catalogued civilian vehicles cast hard-edged,
dark shadows straight down. The outline follows the actual transformed
source triangles. The interior retains configured opacity, currently 179/255
(about 70%). Parser, template and checked live INI use `SoftnessPixels=0`.
Experimental positive widths soften a configurable band inward at the outline
*(retired 10 December 2026: only with the [hidden flag](#retired-soft-shadows);
the templates no longer list `SoftnessPixels`)*.
Stencil and
feather coverage use full drawable resolution, with no reduced-detail mesh,
pose quantization or reduced update rate. Edges retain the game's antialiasing.
Roads, roofs, inclined faces and
other vehicles can receive a shadow. Small vehicles use the same receiving rules
as large ones; the caster and its attached parts are excluded by owner identity.

A vehicle outside the camera view can still cast onto a visible road. Membership
comes from model lifetime, and offscreen casters are filtered by the selected
shadow range (a percentage of world draw distance) and whether their downward footprint reaches collected
surfaces. The filter follows the active render camera, including free camera.
A vertical wall has zero area under strictly vertical projection, so it cannot
receive a finite shadow patch. Sloping sides can.

| Control or setting | Meaning |
| --- | --- |
| F2 | Detached free camera when enabled. |
| F3 | Gameplay HUD, including FPS. |
| **Toggle shadows** in Control Setup | Temporarily toggle the selected shadow setting off/on during focused, unpaused flight/free camera. If startup is 0, first press enables setting 5 for comparison. |
| `[Shadows] Setting` | Whole number 0–5; see the six modes below. Template and live file use 5. |
| `[Shadows] DrawDistancePercent` | Whole number 0–100, default 100. Percentage of the selected overall draw range; reduced ranges fade at their outer edge. |
| `[Shadows] Enabled` | Legacy compatibility only when Setting is absent: true maps to 5, false to 1. |
| `[Shadows] OpacityPercent` | Whole number 0–100; default/current 70. Applies to vanilla, hard and soft shadows before distance fading. Zero is invisible; 100 is fully opaque enhanced coverage or the original vanilla material strength. |
| `[Shadows] Opacity` | Legacy 0–255 input, used only when OpacityPercent is absent; converted to the nearest whole percentage. |
| `[Shadows] SoftnessPixels` | *Retired 10 December 2026; no longer in the templates.* Default 0 gives hard edges. The abandoned softening accepts any whole number 1–512 in physical pixels, and applies only when `EnableAbandonedSoftShadows=true`. Restart after editing. GPU backend only. |
| `[Shadows] EnableAbandonedSoftShadows` | *Hidden, since 10 December 2026.* `true` lets `SoftnessPixels` reach the renderer; default `false`. Unsupported. [Retired soft shadows](#retired-soft-shadows) |
| `GP_SHADOW_BACKEND=stencil` | Explicitly select the normal GPU path for a diagnostic launch. Unset has the same effect with the native GL context. |
| `GP_SHADOW_BACKEND=cpu` | Use the retained CPU silhouette/receiver implementation for comparison or recovery. |
| `GP_SHADOW_FEATHER=0` | Forces hard GPU shadows, skipping mask allocation, resolve and filtering. Unset or `1` respects `SoftnessPixels`, including 0. Other values fail initialization. Stencil backend only. |
| `GP_SHADOW_BATCH=0` | *(8 December 2026.)* Draws each GPU stencil caster in its own group, in order, as stage 2 did. Pictures are identical. Unset or `1` groups casters whose screen rectangles do not touch. Other values fail initialization. Stencil backend only. [Batching](SHADOW-BATCHING-20261208.md#settings-and-diagnostics) |
| `GP_SHADOW_TRACE=1` | Receiver/caster, original-suppression, sampled offscreen animation poses and failure diagnostics. Since 8 December 2026 the `[vehicle-shadows]` line ends with `batches=N`, the renderer calls that frame. Since 10 December 2026 it also prints `[cockpit-shadows]` lines ([cockpit shadows](#cockpit-shadows)). |
| `GP_COCKPIT_SHADOWS=0` | *(10 December 2026.)* Turns off only the [cockpit shadows](#cockpit-shadows) for a launch. World shadows are unchanged. |
| `GP_RENDER_PERF=1` | Renderer wall-time and submission counters; includes driver waits, not an isolated GPU timer. |

Backend selection is fixed when the shadow manager is configured. Unknown backend
names fail configuration. The session toggle lasts until restart, when the game restores the startup choice. Setting 1 toggles the original projection, whereas settings 2–5 toggle their selected enhanced coverage. Setting 0 can temporarily enable setting 5. A held key does
not repeat, and focus/menu transitions require release before another toggle.
Both the enhanced player shadow and its matched original flat projection stay
hidden while the session toggle is off. Feather width is controlled through the INI *(retired 10 December 2026; [hidden flag](#retired-soft-shadows))*; no menu,
or independent mask-resolution control is exposed. Shadow distance is controlled separately below. The diagnostic feather choice is
read at first GPU shadow initialization and lasts for that GL context.
See [controls](CAMERA-TOOLS.md) and
[configuration](NATIVE-CONFIG.md).

## INI coverage and distance

Edit the `[Shadows]` section in `build/GPoliceNative.ini` and restart. The shipped
and current live settings preserve the previous all-vehicle/debris appearance:

```ini
[Shadows]
Setting = 5
DrawDistancePercent = 100
OpacityPercent = 70
```

| Setting | Casters |
| --- | --- |
| 0 | No vehicle shadows, including the original player projection. |
| 1 | Original flat player-ship projection only. |
| 2 | Enhanced player-ship stencil shadow only; no debris. |
| 3 | Player, allied and enemy mission vehicles; no ambient civilian traffic or debris. |
| 3–5 | *(10 December 2026.)* These casters also shade the inside of the player's cockpit; see [cockpit shadows](#cockpit-shadows). |
| 4 | All catalogued vehicles, including civilian traffic; no debris. |
| 5 | All catalogued vehicles and their individual debris pieces. |

The existing vehicle catalogue still includes road vehicles, mobile artillery,
droids and gunboats alongside aircraft. These settings choose which objects
**cast** shadows; excluded vehicles remain receiving and blocking geometry.
Consequently setting 2 can still put the player's shadow on a civilian car.
Modes 2–5 use the normal GPU stencil backend; an explicitly requested CPU
comparison backend keeps the same coverage policy.

The distinction between mission vehicles and civilian traffic comes from the
original runtime object, not the mesh name or a guessed resource ID. The bounded
model-owner walk reaches the vehicle entity. Original constructor `41337F`
installs civilian traffic type `50066C`; mode 3 excludes that type. Mission
vehicles remain eligible regardless of ally/enemy side or shared civilian-looking
assets. This is the game's ambient-traffic distinction, not a classification of
passengers or mission narrative. The catalogue remains the initial vehicle gate;
this policy does not turn arbitrary scene objects into shadow casters.

Debris is identified by the selected original polygon, not size: exported
fragment descriptors retain the SHP scale and have no child faces. Modes below 5
reject them. The visible draw path uses its queued selector; the registry and
animation paths use model offset `96`. Invalid polygon selectors remain rejected.
The common policy runs before offscreen transform refresh, and at visible caster
collection. Receiver capture still runs independently of caster eligibility.

`DrawDistancePercent` multiplies the active overall range at guest address
`53DFF4`. For example, 50 limits shadows to half the selected overall range;
100 matches the entire range. Zero hides shadows without changing the stored
mode. This setting is distinct from `[Camera] DrawDistancePercent`, which controls
the overall scene. The world range is reread each frame, so native extended and
atmosphere modes retain their established meaning. Distances are measured from
the active render camera in three dimensions, including detached free-camera
views, to the caster origin. Visible hulls, unseen registered hulls and the player
share the same limit. Visibility itself never becomes the eligibility test.

For values 1–99, opacity stays unchanged through the inner 85% of the resulting
shadow range. In the final 15%, a smooth cubic curve falls to zero with zero slope
at both ends: with normalized transition position `t`, coverage is
`1 - t*t*(3 - 2*t)`. A shadow at the midpoint of this band has half its configured
opacity. At or beyond the edge it contributes no pixels. At 100 there is no
additional shadow-specific fade; the overall scene range remains the boundary.
The CPU calculates one distance/factor per caster; the existing GPU composite
uses the resulting alpha. This does not reduce geometry detail, resolution or
update rate, and does not soften hard edges. Opacity is rounded to the renderer's
existing 8-bit alpha representation.

The vehicle manager checks distance before building a caster and again when
submitting its opacity. The registry applies the reduced radius before footprint
selection. Animation eligibility uses that radius and the same mode filter,
retaining the earlier offscreen-heading fix. A fragment's distance origin is its
pivot-adjusted geometry origin, as in the previous collector. Attached vehicle
components retain their own origins, so very large multipart vehicles can begin
to fade at slightly different positions. Demo replay continues to consume its
recorded animation decisions rather than reinterpret them under a new setting.

Vanilla mode retains the original queued projection. At OpacityPercent=100 and
full distance coverage, its material is unchanged. Otherwise its matched draw temporarily multiplies
vertex alpha by configured opacity and distance fade, and enables alpha blending without depth writes. The renderer
copies these vertices before batching; it restores the scope immediately after
the projection. Later hulls and HUD packets do not inherit the fade. Off mode,
F4 mute and enhanced modes suppress that exact projection by its model, resource
and transform identities, leaving original queue side effects intact.

`Setting` takes precedence over legacy `Enabled` if both occur in an old INI.
With no Setting, an explicitly saved Enabled=true maps to 5 and false maps to 1,
preserving the previous enhanced-versus-original behavior. With neither key, the
parser selects 1 for old unconfigured/reference comparisons. The template and
live file explicitly select 5. Values outside Setting 0–5 or distance 0–100,
fractions and duplicate keys are rejected transactionally. OpacityPercent accepts
whole numbers 0–100 and overrides legacy Opacity when both are present. An older
Opacity value is converted with `(value*100+127)/255`, rounded to the nearest
whole percentage; for example 179 becomes 70 and 100 becomes 39. Rendering
converts percentages to 8-bit alpha with `(percent*255+50)/100`, so the default
70 remains exactly 179 and preserves current enhanced darkness. Neither F4 nor a
build writes these choices. See the [implementation and validation record](SHADOW-SETTINGS-20261103.md).

## Frame flow and division of work

A *receiver* is an opaque surface on which a shadow can be visible. A *stencil
buffer* stores a small integer beside each depth sample; it lets the GPU mark
coverage without changing the scene's colour or depth.

```mermaid
flowchart TD
    A[Live vehicle registry and exact current poses] --> C[CPU distance and footprint selection]
    B[Opaque world and vehicle draws] --> D[CPU receiver reconstruction and spatial index]
    C --> E[Cached source mesh and selected receiver triangles]
    D --> E
    E --> F{All receivers at exactly one horizontal height?}
    F -->|Yes| G[GPU projects triangles directly into stencil coverage]
    F -->|No| H[GPU creates closed downward volumes and combines coverage]
    H --> I[GPU removes portions blocked by higher collected surfaces]
    G --> M[Full-resolution GPU coverage mask]
    I --> M
    M --> J[Filter narrow edge and replay original receiver depth once]
    J --> K[Cockpit and HUD]
```

At frame start, `gp_native_shadow_live_frame_begin` resets current-frame
collection. The original game draws the world normally. The material observer
records eligible projected faces, and the draw hooks capture visible vehicle
poses. Each receiver is reconstructed once from screen position, reciprocal
depth and the saved camera. The collector also preserves its **original screen
vertices**, including depth and reciprocal W, for exact final replay.

At the original world-complete seam, `gp_native_shadow_live_world_complete`
validates and adds the player's current Havoc/Venom pose, refreshes offscreen
vehicle transforms, and submits all contributing vehicles through the shared
manager. Player suppression still matches the original queue record, but no CPU
player silhouette or provisional collision mesh is built in GPU mode. The
original queue remains intact. After shadows, the adapter switches to cockpit
layer 2, then draws the HUD. The hash-guarded
[integration script](../scripts/integrate_native_shadows.py) still reproduces
these hooks; generated original code is not manually patched for the GPU path.

The CPU retains lifecycle checks, source lookup, ownership, exact pose bounds,
receiver unprojection, the spatial index and coarse whole-triangle selection.
It no longer unions silhouette polygons, clips each silhouette against receiver
planes, subtracts higher polygons, triangulates the result or projects that
result for GPU shadows. OpenGL performs those coverage operations. This is not
a complete GPU rewrite of the original engine or an independent scene renderer.

## Source identity, current poses and offscreen vehicles

The player uses the existing Havoc/Venom geometry and lean-adjusted pose. The
other-vehicle catalogue has 63 skins, 105 resource IDs, 102 distinct meshes and
1,588 archive locations. These are asset identities, not a live vehicle count.
[The catalogue report](VEHICLE-SHADOWS-20261102.md) and
[exporter](../scripts/export_vehicle_shadows.py) preserve their provenance.

Constructor `47A2D8` registers models after initialization; destructor `47A2E4`
removes them before reuse. These hooks run while shadows are disabled too. Visible
poses come directly from draw records and are deduplicated. For unseen models,
original function `47A59C` refreshes the transform using tick `53B8B8`. Resident
resource headers and tagged unloaded archive handles can both identify a source;
shadow discovery does not load or pin unseen game resources.

### Explosion debris and selected polygons

An exploding vehicle can reuse its complete SHP asset for each flying fragment.
The original model's field at offset `96` selects a single polygon; `FFFFFFFF`
means the complete model. Identifying only the archive resource therefore gives
every fragment the wrong, vehicle-sized shadow. The native collector now resolves
that selection on every collection, independently of its cached archive lookup.

The exporter retains original polygon order and produces 4,538 compact fragment
meshes across the 102 distinct vehicle meshes. Each fragment has only its own
corners and triangle fan. Archive aliases share immutable fragment arrays. This
keeps the GPU buffer cache stable and makes bounds, lowest height and CPU fallback
outlines use the same selected geometry. Fragment buffers are uploaded on demand,
not all at startup. A missing or out-of-range selection omits that caster instead
of substituting the entire vehicle. Switching selections or reusing a destroyed
model address cannot retain a previous frame's fragment.

Debris rotates around a local pivot as well as having a selected polygon.
Original renderer `48E6C4` converts the pivot at transform offset `22` into raw SHP
coordinates with signed nearest rounding, subtracts it from the selected corners,
then transforms them. `gp_native_shadow_caster_shape` follows that conversion and
moves the equivalent rotated, scaled offset into the submitted world origin.
It preserves immutable mesh data and bounds the final conversion to the existing
32-bit position representation; rounding that origin introduces at most half a
world unit per axis. Unsupported pivot values fail closed. The same helper is
used by visible and offscreen collection. Debris projects shadows only onto
surfaces below its lowest transformed corner, with the existing two-unit
separation. It does
not use road vehicles' allowance around the model origin: the adjusted fragment
origin may lie outside the piece, which otherwise permits projection onto a
surface above it. This ceiling is shared by GPU and CPU submission.

Visible debris has a separate original draw path. The guarded integrator wraps
its seven lifted `48FB35 → 48E6C4` calls, preserving resource locks, original
drawing and unlocks. Resolved draw flag `8000` selects the polygon at record
offset `24`; the draw's transform supplies its pose and pivot. Capturing this
path also assigns receiver ownership to the fragment and prevents a duplicate
registry submission. Unseen fragments use model offset `96` and the original
`47A59C` transform refresh, so they do not need to appear in the camera first.

The [debris correction report](SHADOW-DEBRIS-20261103.md) records exhaustive
catalogue checks, visible/offscreen regressions, GPU coverage tests and the
remaining live explosion visual check. `GP_SHADOW_TRACE=1` emits bounded
`[shadow-debris]` samples with collection path, model, polygon and mesh counts.
The projection direction, opacity, hard default and experimental softness are
unchanged by this correction.

### Offscreen orientation

Refreshing a transform alone does not advance its animation. The original outer
animation tick `402038` can skip a model whose visibility bit is clear, leaving
its heading stale while its movement continues. Before rendering, the native
bridge now treats registered, catalogued non-player models within the selected
shadow range and allowed by the active mode as eligible at the three original animation/expiry visibility
reads (`401F5A`, `40209A`, `402DB6`). The original animation code still owns the
turning, timing and callbacks. There is no extra animation tick, velocity-derived
heading, hidden mesh submission, or write to the real visibility flag.

The animation record's flag pointer normally belongs to a spatial component,
not directly to the drawable SHP model. Original constructor `47A63C` identifies
that component with type `51E244` and links its model at offset `18`. The native
helper follows this checked link, then requires that model to be registered and
of type `51E22C`. Direct model references are also accepted. A missing, unknown,
destroyed or non-vehicle model keeps the original animation decision. Treating
the flag owner as the drawable model would reject all observed offscreen records.

`gp_native_shadow_animation_visibility` runs outside an open drawing pass. It
checks the native shadow session, F4 state and mission identity, then asks the
lifetime registry to validate the source/owner and refresh its lazy position at
simulation tick `509E90`. Squared three-dimensional distance uses the current
selected shadow percentage of the world range and most recently prepared render-camera origin. Since the
current frame's receiving faces have not yet been collected, this animation
check conservatively covers eligible models throughout that range. Later shadow
selection still applies the exact receiver-footprint rejection. This can update
more poses than ultimately cast visible shadows, but avoids drawing hidden
geometry or making heading depend on a previous frame's shadow visibility.

The three reads pass through `gp_demo_tools_animation_visibility`. During live
play it journals the final animation decision using existing IDs 51–53; replay
consumes the saved bit without re-evaluating shadow settings, spectator distance
or refreshing a transform first. This preserves recorded animation order and
older revision-5 files' decisions. Other simulation visibility queries and all
render culling remain unchanged. See [recording/playback](DEMO-TOOLS.md) and the
[dated correction and validation](SHADOW-ORIENTATION-20261103.md).

Selection reads world distance `53DFF4` each frame, applies the shadow percentage
and compares caster origin with render-camera origin in three dimensions. An XZ
footprint test additionally rejects unseen vehicles that cannot affect any
collected surface. Already visible draws receive the same shadow-range limit. See [world options](NATIVE-WORLD-OPTIONS.md) for
the original `V_FAR` prerequisite for extended draw distances.

Each model's exact orientation and scale determine its lowest vertex and XZ
bounds. A 128-entry cache shares only identical source-vertex pointers, vertex
counts, all nine Q14 matrix values and scale. Q14 uses 16,384 for one. Translation
is applied from the current origin every frame. The offscreen check and later
submission reuse these same bounds; an instance does not transform all its
vertices twice. No pose is rounded or held over for performance.

GPU source buffers are cached separately by immutable vertex/triangle identity
and counts. Expanded triangle positions upload once per distinct mesh per GL
context. Each draw sends the current pose as uniforms; it does not re-upload
posed vertices. Shader uniform locations are cached at initialization. The
renderer owns these programs, buffers and its private vertex-array object and
releases them before deleting its GL context.

## Untextured facade depth — 2026-11-05

Untextured projected polygons now use the same explicit world-depth policy as
textured surfaces. Previously, six live polygon adapters bypassed this policy,
leaving opaque colour without depth and allowing shadows on geometry behind a
facade to show through. The repair applies to every use of those six families,
including indexed and clipped, flat and Gouraud shading. Eligible untextured
surfaces also enter normal receiver/blocker collection. Transparency keeps depth
testing without depth writes; cockpit and menu layers retain their existing
policies. The prior solid/shadow/effects ordering remains active.

The [polygon guide](NATIVE-POLYGON-VARIANTS.md#world-depth-and-shadow-occlusion--2026-11-05)
explains the cause, component flow, regression coverage and rollback. The old
adapter fails both the new bound-owner depth test and an actual GPU facade
occlusion test; the fix passes all six families in the hard/soft 0/2/4-sample
matrix and all 114 CTests. See [dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-8570fc77f60b)
for Mission 4 runtime checks and their limits. No asset replacement or
motel-specific exception is involved. Unsubmitted/back-facing roof geometry and
keyed-cutout receiving remain separate limitations described below.

## Receiving surfaces and ownership

Only opaque world-layer triangles that write depth and do not need keyed cutout
sampling are collected. Blended effects and keyed cutouts are excluded. Nearly
vertical and degenerate faces are rejected because they have no useful downward
projected area. The original fixed-point transform/projection is respected by
reconstructing the already submitted vertices rather than independently rendering
a different copy of each model.

Static geometry has owner zero. Model parent traversal stops at the first
non-model entity, grouping a body with its attachments without grouping unrelated
vehicles under the shared world manager. Per-caster receiver selection excludes
that owner only. The same filtered set supplies receiving and blocking geometry.
There is no receiver-size threshold.

The player's ceiling is its lowest transformed vertex minus two world units.
Other vehicles use origin Y plus the greater of zero or the lowest relative
vertex Y, plus 32 world units. This permits roads beneath ground vehicles whose
wheels extend slightly below the road. These are height tolerances, not size tests.
The GPU clips crossing receivers at the caster ceiling; surfaces wholly above
it cannot receive or block that caster's shadow.

**Collection is not a complete view from the light.** A back-facing or
camera-culled roof that the original renderer never submits is unavailable to
both backends. GPU stencil work does not invent that missing blocker. Custom
uncatalogued vehicle meshes also remain outside casting coverage. Correct
occlusion through every overhang requires an independent geometry source.

## GPU coverage, volumes and first-hit blocking

The render target now uses packed **24-bit depth plus 8-bit stencil**, alongside
the existing RGB8 colour buffer. The renderer still requests and verifies the
exact selected sample count. It does not silently substitute 4× for 2× MSAA.
Stencil operations run per sample. Feathering modifies colour opacity later;
it does not change those coverage or occlusion decisions.

For exactly horizontal candidates at one identical height, a vertex shader
transforms source vertices, sets their height to that plane and projects them.
The stencil operation replaces the coverage bit, so overlapping source triangles
cannot darken twice or overflow a counter. This specialization needs one coverage
draw and one receiver-composite draw; it is geometrically the same projection.
Feathering writes its mask in that same coverage draw, avoiding an extra mask
draw on flat surfaces. MSAA requires a mask resolve.
It applies only when every selected receiver vertex has exactly the same stored
height. Other geometry takes the full path.

For slopes and multiple levels, a geometry shader receives each original source
triangle, transforms it, normalizes its projected winding and creates a closed
triangular prism extending vertically from the caster ceiling to Y = −16,777,216.
That bottom is below the collector's supported world-coordinate range. Front and
back caps close the volume. OpenGL depth clamping retains coverage at the near
and far planes. The GPU uses **depth-fail counting**: the stencil count changes
when a volume face is behind the current scene depth. This determines whether
the visible depth sample lies inside a volume, including when the camera itself
is inside the projected shadow.

Seven stencil bits hold the temporary winding count; the high bit holds the
accumulated shadow mask. At most 127 source triangles are processed in one batch.
Each prism contributes at most one winding at a sample, so the seven-bit count
cannot wrap back to zero within a batch. A colourless full-screen triangle folds
nonzero counts into the high bit; clearing only the low bits preserves the union
for the next batch. Mixed source winding and more than 255 overlapping faces
therefore cannot cancel a shadow. Scissoring restricts clears, folds and drawing
to the selected receivers' visible screen bounds, with an antialiasing margin.

To prevent a roof shadow also appearing on the road below it, the same shader
creates downward blocking prisms from receiver triangles below the caster
ceiling. It clips triangles crossing that height and removes covered samples from
the accumulated mask. Its top cap uses the original receiver clip coordinates,
not a fresh projection of reconstructed world positions. The cap is inset into
the volume by approximately one depth24 step, with the sign chosen according to
which side of the plane the camera occupies. This prevents the receiver from
blocking itself when depth values round, including views from below. This small
allowance affects blocking only; it does not pull the final shadow toward the
camera or alter its colour/edge filter. Height clipping can produce two prisms, so blocker batches
contain at most 63 input triangles. If the entire candidate height range is at
most one world unit, no surface can be meaningfully above another and this pass
is skipped. A partial roof blocks only its own footprint; uncovered road remains
eligible.

Blockers use `GL_LESS` together with the inward cap allowance. Using reconstructed
cap depth and `GL_LEQUAL` erased distant shadows; switching only the comparison
still left missing coverage on slopes. Exact cap coordinates and the allowance
complete that correction. Source volumes retain `GL_LEQUAL`. Finite depth
precision still limits the separation of extremely close surfaces; this is not
a slope-dependent bias applied to the final coloured shadow.

## Adjustable GPU edge feather — 2026-11-03

*10 December 2026: this feather is retired. It still works as described below, but only when the hidden `EnableAbandonedSoftShadows` flag is set. Otherwise `main.c` passes a radius of 0. See [retired soft shadows](#retired-soft-shadows).*

`config_schema.inc` validates `SoftnessPixels` as a whole number from 0 to 512.
Missing keys in older files use 0 (hard); invalid values fail configuration instead of
being silently rounded or clamped. `main.c` passes the value into
`gp_render_options.shadow_softness` before context creation. The renderer checks
the same upper bound. The selected radius and optional hard override are fixed
at first shadow initialization for that context. Zero bypasses all feather
storage and passes. The CPU comparison backend does not use this setting.

The mask stores the completed union of a caster's coverage in an **R8 image**:
one normalized eight-bit channel, zero outside and one inside. Filtering this
union avoids bright lines along individual source-triangle boundaries. This is
a screen-space appearance mask, not a lower-resolution light-space shadow map.
The CPU does not blur pixels, rebuild silhouettes or read back this image.

`stencil_prepare_mask` allocates reusable storage at the drawable's exact width
and height. With MSAA, its R8 renderbuffer has the exact same sample count and
shares the scene's existing depth/stencil attachment. A second R8 texture holds
resolved coverage, without resizing during the resolve. With AA off, rendering
goes directly into the texture. Depth is reattached each submission because the
renderer can recreate its own targets. Size/sample changes recreate mask
storage, and context shutdown releases it.

The flat path writes one into the mask while setting stencil coverage. The full
volume path finishes source union and higher-surface subtraction first, then
uses one stencil-tested triangle to copy surviving coverage. Neither accumulates
opacity in the mask. The existing scissor rectangle bounds clears, drawing and
MSAA resolves. Sampling clamps to its initialized texel centres and returns zero
beyond it, keeping previous casters' uncleared pixels out of this filter.

At radius 6, the unchanged composite fragment shader applies a thirteen-by-thirteen Gaussian filter
with a two-pixel standard deviation, normalized over integer offsets −6 to +6.
Forty-nine bilinear fetches evaluate those 169 weighted samples by pairing
adjacent taps: seven fetch positions on each axis, at zero and approximately
±1.4073, ±3.2942 and ±5.2018 pixels. Their weights are approximately 0.199676 at
the centre, then 0.297323, 0.091848 and 0.010991 for each symmetric pair member.
The filter reaches six physical pixels per axis, independent of logical game size or camera distance. Fully
covered interiors sum to one, preserving configured opacity exactly. Only
original stencil-covered samples are composited, so the feather retreats inward
and cannot make an outward halo on the ship or a nearer building. It is a narrow
edge treatment, not a physical area-light penumbra.

Other positive radii use a separable Gaussian: a horizontal pass followed by a
vertical filter during the final receiver composite. A Gaussian's two-dimensional
weights are the product of the two one-dimensional weights, so this covers the
full kernel without a quadratic number of samples or gaps between widely spaced
taps. The radius is the support on either axis, with standard deviation equal to
radius divided by three. Adjacent integer taps are combined using bilinear
sampling; an odd last tap is handled individually. The CPU calculates normalized
weights once per context, and the GPU performs all pixel filtering. At the maximum
512-pixel radius, there are 256 positive tap pairs plus their mirrored negative
partners and the centre on each axis. No new compute API is required.

The horizontal result uses a reusable full-resolution R16F texture (one
16-bit floating-point channel), keeping intermediate precision for broad, faint
gradients. Its framebuffer has no depth/stencil attachment. That pass temporarily
disables depth, stencil and blending and writes every pixel in the initialized
scissor rectangle. The final vertical composite restores the scene framebuffer
and original depth/stencil tests. Bounds expand with the chosen radius, and both
passes reject samples outside initialized storage, so stale pixels cannot leak
between casters. The intermediate is recreated with the mask on size/sample
changes and released during context shutdown. The six-pixel path needs no such
intermediate and retains its existing shader/output.

With current `OpacityPercent = 70`, roughly 30% of the original surface colour remains
in a fully covered interior. The edge becomes more transparent; no additional
global transparency is applied. Very small or thin distant features can be
lighter throughout because they have no interior wider than the filter.
Independent overlapping casters can still darken each other. Missing-roof and
cutout limitations are unchanged. *(8 December 2026: darkening overlaps once is a
[possible later step (reference)](HISTORICAL-REFERENCES.md#ref-ed81fb76c426).)*

Stencil resolution follows the game drawable and its selected AA. The feather
mask also remains full resolution; `SoftnessPixels` changes width, not resolution.
At very large widths, small shadows may have no fully opaque interior at all:
this is expected filtering, not a change to the global 70% opacity. A future lower-resolution mask would need a different resolve
and filtering path; it would trade bandwidth for less precise edges.
`GP_SHADOW_FEATHER=0` provides a hard comparison without changing INI files or AA.

## Final depth, opacity and state restoration

The final draw replays the selected receiver triangles' **original** screen
coordinates, depth and reciprocal W. It uses `GL_EQUAL`, reads the coverage bit,
and alpha-blends black, modulated by the optional GPU feather, without writing
depth. Both the ordinary and replay vertex
shaders declare invariant position and use the same position arithmetic. A
nearer building or ship therefore rejects the replay of a road behind it.
Unlike the CPU decal path, the GPU composite needs neither a two-unit receiver
lift nor polygon offset. This removes that source of view-dependent depth lines.

On a successful composite fragment, the coverage bit is cleared. Duplicate or
coplanar receiver faces cannot repeatedly darken the same sample for one caster.
Different casters remain independent and can overlap, as before. Depth precision
is still finite; exact coplanar surfaces from different owners cannot be
distinguished by depth alone.

After each caster the backend disables stencil, scissor and depth clamp, restores
colour/depth masks, depth comparison and the main program/vertex-array bindings.
Normal material submission sets its own blend/depth/polygon-offset policy. A
regression draws UI immediately after shadows in the same frame to check this
boundary. The backend flushes earlier normal draws before using their depth and
never reads GPU results back during gameplay.

*8 December 2026:* the restoration now runs once per batch, normally once per frame, instead of after each caster. It restores the same state and leaves the scissor box at the last submitted caster's rectangle, as before. A new fixture compares 57 lines of post-shadow GL state and the depth/stencil buffer with stage 2. [Batching](SHADOW-BATCHING-20261208.md#byte-for-byte-comparison-with-stage-2)

The original player flat projection remains suppressed at actual draw
consumption, including deferred queues. Payload, transform and model must all
match the known record, leaving unrelated uses of the same source visible. GPU
queue staging retains identity/camera only; it does not copy a CPU shadow mesh.

## Capacity, memory and failure behaviour

| Bound or owned storage | GPU-path behaviour |
| --- | --- |
| 32,768 scene receiving triangles | Shared by player and other vehicles. Overflow invalidates the set rather than drawing a partial result. |
| 4,096 grid buckets; 131,072 entries; 8,192-world-unit cells | Optional acceleration. Large faces remain eligible; unsuitable queries, allocation failure or entry exhaustion fall back to scanning. |
| 256 initial caster entries | Grows when every entry is occupied by a contributing caster. Unused old entries can be reused. *(9 December 2026: found by an identity index of at least twice the capacity; without memory for it, by the scan.)* |
| 512 exact pose entries *(128 until 9 December 2026)* | Store bounds/floor for GPU mode, not dynamically allocated silhouette pieces. A 4,096-slot table remembers where each pose was stored; a hit is confirmed against the whole pose. |
| Model lifetime registry *(index added 9 December 2026)* | Grows from 256 entries and aborts if it cannot, as before. Its hash index is at least twice the capacity and is refilled in place on removal; without memory for it, lookups scan. |
| 32,768 selected receiver triangles | One reusable CPU transfer buffer, about 2.63 MiB, plus a reused GL streaming buffer sized for the current selection. |
| Source buffers | One cached immutable triangle-position buffer per encountered source, released with the context. |
| Feather coverage | One full-resolution R8 texture, plus an R8 renderbuffer at the selected MSAA count. Scene depth/stencil is shared. At 3200×2000 and 2× MSAA, nominal extra colour storage is 19.2 MB (18.31 MiB), before driver layout overhead, reused across all casters. |
| Custom-width intermediate | For positive radii other than 6, one additional full-resolution R16F texture adds 12.8 MB (12.21 MiB) at 3200×2000. Combined feather colour storage is then 32 MB (30.52 MiB) at 2× MSAA. Width does not multiply these allocations; every caster reuses them. Hard mode allocates neither mask nor intermediate. |
| 127 source / 63 blocker triangles per stencil batch | Prevent count wrap without dropping source triangles or limiting total model complexity. |
| Casters per renderer call *(8 December 2026)* | All casters of a frame share the 32,768-triangle transfer buffer and are drawn in one call. If a caster's selection does not fit beside earlier casters, the batch is drawn first and the caster is selected again into the empty buffer, keeping its own 32,768 limit. The caster list starts at 64 entries and doubles; a failed growth draws the batch so far. [Batching capacity](SHADOW-BATCHING-20261208.md#capacity-and-failure) |

The existing CPU mesh/geometry and subtraction scratch allocations remain owned
by the shared managers, but GPU mode does not populate silhouette piece caches
or use the CPU 4,096-output-triangle and 512-fragment limits. Avoid claiming that
all shadow memory or every CPU operation has been eliminated. Receiver capture
also stores 48 bytes of original screen data per triangle for exact replay.

Allocation failure, invalid geometry and GL errors remain explicit failures.
There is no automatic quality downgrade or stale-pose reuse. Collector failure
omits the invalid collected result; a GL submission failure is fatal to the
renderer. The diagnostic CPU backend is selected explicitly before starting the
game, rather than switching mid-frame and masking a GPU defect.

## CPU reference path and history

`GP_SHADOW_BACKEND=cpu` retains the former continuous silhouette union, exact pose
piece cache, first-hit polygon subtraction, receiver triangulation and camera
projection. The player can provisionally prepare a collision mesh and then refine
it against collected faces. CPU output uses the two-world-unit receiver lift and
constant polygon offset `0/-1`. These operations are still tested, but their
presence in source does not mean the default GPU path performs them.

The [earlier optimization](SHADOW-OPTIMIZATION-20261102.md) measured 4.090 to
1.416 milliseconds of CPU preparation with projection/drawing mocked. Its 65.4%
figure belongs to that older fixture, not to this GPU implementation. The
[receiver correction](SHADOW-RECEIVERS-20261102.md) preserves the later ownership,
first-hit and constant-bias evidence. The GPU path preserves their intended
receiving rules but is not claimed to be byte-identical to CPU triangulation at
every rasterized boundary.

## Validation, diagnosis and maintenance

[SHADOW-WIDTHS-20261103.md](SHADOW-WIDTHS-20261103.md) records custom-width correctness
checks; rendering-cost tests were explicitly excluded by the user.
[SHADOW-FEATHER-20261103.md](SHADOW-FEATHER-20261103.md) records the earlier six-pixel validation
and its added cost. [SHADOW-GPU-20261102.md](SHADOW-GPU-20261102.md) preserves the
hard-shadow checkpoint, benchmark method/results and private game captures.
The reports distinguish CPU submission time from completion time including
GPU work and readback synchronization; neither is a whole-game FPS promise.
Feathering adds filtering, mask bandwidth and an MSAA resolve per caster; the
volume path also adds one mask draw. Custom positive widths other than 6 add
the horizontal filtering pass. Flat coverage writes both masks in its
existing draw. Hard-shadow timings must not be quoted as feathered timings.
GPU shadow cost varies with receiver complexity, source geometry, screen coverage
and the graphics hardware. Sloped/stacked scenes use more GPU passes than flat
roads. Shader compilation and initial source uploads are one-time cold costs.

Run the normal shadow CTest subset and full suite for implementation changes.
`native-shadow-stencil-test` adds actual GL pixel checks at 0, 2 and 4 samples,
in both modes: edge profiles, unchanged interiors, triangle seams, owner/depth
protection and repeated mask reuse are checked.
The runner's `--widths 0 1 12 17 24 48 511 512` adds per-pixel Gaussian-oracle
checks, duplicate-face invariance, owner protection, volume-path equivalence,
storage reuse and post-shadow UI checks at each sample count. It does not time
the renderer. Six-pixel fixtures remain the regression baseline.
`shadow-gpu-benchmark` compares both backends, including drawing and a completion
readback, on 36 vehicles and 10,000 receivers. *(8 December 2026)*
`shadow-batch-compare` and [compare_shadow_batches.py](../scripts/compare_shadow_batches.py)
compare a candidate build with a baseline byte for byte: final frames, depth/stencil
and post-shadow GL state for ten multi-vehicle scenes, every sample count and radius,
and GL 3.1. [bench_shadows.py](../scripts/bench_shadows.py) flies the logged
before/after Mission 1 route. [Batching verification](SHADOW-BATCHING-20261208.md#verification). The
[private runner](../scripts/check_stencil_gpu.py) confines these to a headless
compositor and cleans up its owned runtime. See [TESTING.md](TESTING.md).

For an appearance issue, record the build, backend, view, caster and receiver;
compare F4 off/on at a fixed view. Check close ship/roof ordering, an inclined face,
a small and large vehicle, a partial overhang and a caster leaving the view.
The exact supplied cone angle, every vehicle overlap, full campaign and custom
assets remain acceptance work. Automated gameplay uses copied saves/settings,
a private offscreen display and hardware-free silent audio, as described in
[PRIVATE-AUDIO.md](PRIVATE-AUDIO.md). Do not operate the user's live game.

| Source | Responsibility |
| --- | --- |
| [native_shadow_live.c](../src/render/shadows/native_shadow_live.c) | Backend selection, player/queue identity, receiver observer, frame order and F4. |
| [native_shadow_casters.c](../src/render/shadows/native_shadow_casters.c) | Lifetime, resource identity, owner traversal, animation-range eligibility and offscreen enumeration. |
| [demo_tools.c](../src/demo_tools.c), [integrate_demo_tools.py](../scripts/integrate_demo_tools.py) | Guarded original animation visibility reads and recording/replay of their effective decisions. |
| [vehicle_shadows.c](../src/render/shadows/vehicle_shadows.c) | Current poses, exact bounds cache, coarse selection, backend dispatch and (since 8 December 2026) gathering the frame's GPU casters into one renderer call. |
| [native_shadow_surfaces.c](../src/render/shadows/native_shadow_surfaces.c) | World reconstruction, original screen data, index, owner filters; CPU first-hit reference. |
| [native_shadow_stencil.h](../src/render/shadows/native_shadow_stencil.h) | Receiver transfer layout and GPU callback contract. |
| [native_shadow_stencil.inc](../src/render/shadows/native_shadow_stencil.inc) | GL source cache, shaders, coverage/occlusion passes, composite and state restoration; since 8 December 2026 per-batch upload and set-up and screen-disjoint caster groups. Included by the renderer to share its private GL loader/context. |
| [native_render.c](../src/render/native_render.c) | Packed depth/stencil targets, context and GPU resource lifetime. |
| [silhouette.c](../src/render/shadows/silhouette.c), [native_shadow_mesh.c](../src/render/shadows/native_shadow_mesh.c), [native_shadow_project.c](../src/render/shadows/native_shadow_project.c) | Retained CPU silhouette, receiver/collision and projection path. |

For a diagnostic rollback, launch with `GP_SHADOW_BACKEND=cpu` and preserve the
INI/saves. For full binary recovery with the game closed, the prechange executable
and INI copy are under `local/shadow-gpu-stencil-20261102/baseline/`; restore the
executable only unless settings restoration is explicitly needed. Source baseline
is `9e2525c`. Windows execution remains unverified; see
[WINDOWS-PORT-NOTES.md](WINDOWS-PORT-NOTES.md).
