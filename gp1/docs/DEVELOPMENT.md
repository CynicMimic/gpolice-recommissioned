# G-Police: Recommissioned development record

## 10 December 2026 · Frame-rate work on the `performance-rewrite` branch

This branch carries the first game's frame-rate work since the Beta 2 source. It is not a release, and `main` still holds the Beta 2 source. Every change below keeps the pictures the same: each was checked against the previous code with byte-for-byte image, depth and state comparisons, or with identical guest-memory results. Build and test as described in the [build guide](../BUILDING.md).

* **Vehicle shadows cost less CPU time.** Vehicles whose shadows do not overlap on screen are drawn as one group, and within a group the stencil renderer runs each phase once for all of them: clears, ground coverage, volume and blocker counts, mask copies, edge filter and darkening. Receiver capture unprojects two vertices at a time with SSE2 and stores only the triangles it keeps. Traffic-density lookups for shadows are indexed. ([native_shadow_stencil.inc](../src/render/shadows/native_shadow_stencil.inc), [native_shadow_surfaces.c](../src/render/shadows/native_shadow_surfaces.c), [vehicle_shadows.c](../src/render/shadows/vehicle_shadows.c))
* **Faster reads of the original game's memory.** The engine thread reads guest memory without locks where that is safe, and each face's texture identity is remembered. On 32-bit hosts, cached reads of 1 to 32 bytes are copied inline ([pcrecomp-owner-reads.patch](../patches/pcrecomp-owner-reads.patch); run `python3 -B scripts/verify_patches.py --apply` and `scripts/lift.sh` after updating a checkout). `GP_OWNED_READS=0` and `GP_TEXTURE_MEMO=0` turn the first two off for comparisons.
* **Native model transform.** The routine that turns each model's vertices into camera space (`4875B8`) runs as native C and writes exactly the same guest state ([native_transform.c](../src/native_transform.c)). `GP_NATIVE_TRANSFORM=0` returns to the lifted routine. An oracle that replays the routine and compares every byte it writes is built in and off by default ([model_oracle.c](../src/model_oracle.c)).
* **Repeatable benchmarks.** `GP_BENCH_INPUT` routes in [bench/](../bench/) drive Mission 1 flights, `GP_BENCH_STEP_MS` fixes the game clock so every build reaches the same frames, `GP_FRAME_LOG` writes a per-frame CSV, and the `capture NAME` route step saves a frame to `GP_BENCH_CAPTURE_DIR`. [bench_shadows.py](../scripts/bench_shadows.py) and [bench_traffic.py](../scripts/bench_traffic.py) fly them; [compare_shadow_batches.py](../scripts/compare_shadow_batches.py) compares shadow pictures between two builds. Benchmark captures come from your own disc: keep them private.
* **Attract-demo diagnostics.** `AttractLog = 1` under `[Diagnostics]` writes a log for each shipped menu-idle demo, so two runs can be compared step by step ([attract_log.c](../src/attract_log.c), [read_attract_log.py](../scripts/read_attract_log.py), [compare_attract.py](../scripts/compare_attract.py)). It is off by default. Weapons of Justice logs whether civilian collisions apply and how each scripted scene ends.

An experimental OpenGL 4 shadow submission was built and measured during this work. It drew the same pictures but was slower, so it is not included.

## 6 December 2026 · Public Beta 2 source

The public checkout carries the native source from development checkpoint `b1d86c7`. The first game lives under `gp1/` and includes its own importer, pinned recompilation framework patches and disc-derived table generators. The shared settings renderer loads the locally prepared body and title atlas headers during compilation. [Current build instructions](../BUILDING.md)

On x86-64 Linux, the contributor preparation used the PC OEM v1.19.2 executable (SHA-256 `7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`) and matching PC game data. The check used cached copies of the pinned upstream framework and Python wheels. It applied the patch stack, generated the snapshot and lifted C locally, verified 151 native register handoffs, and passed all six checksums in `disc-tables.sha256`. The three CPU regressions in the build guide passed on a Release configuration. They cover control-menu input, billboard textures and the selective bloom catalogue. A separate x86-64 Debug link with `-O0 -g0` built the full native player (SHA-256 `b3027e8ccfd87ed0dea1f4b95d8abf794037ae4b2f8f748e28de988f6dd23adc`). The launcher preflight used `python3 scripts/play_native.py --check --audio isolated --config ABSOLUTE_TEST_INI --saves ABSOLUTE_TEST_SAVES`, a private HOME and the contributor INI. It validated the binary, snapshot, configuration and disc data. It took no gameplay input.

For this source distribution, see [building and testing from your own disc](../BUILDING.md). Historical results below describe their recorded checkpoints.

## 2026-11-08 — Contributor source distribution

The [contributor build guide](../BUILDING.md) documents disc import, local generation of the development fixtures, the original-art defaults and the portable regression commands. The [historical reference index](HISTORICAL-REFERENCES.md) identifies private supporting material cited by the guides.

## 2026-11-08 — Restored Control Setup title and separated debug bindings

The original metallic title now draws above both input tabs. The first two mouse buttons read Left Click and Right Click. A full-width Debug controls divider separates navigation and debug bindings and stays out of keyboard and mouse selection. [Controls guide](CONTROL-SETUP.md) · [Original and Recommissioned layout checks (public measurements)](measurements/control-setup-layout-20261108.json)

## 2026-11-08 — Unified controls and selectable gamepads

The scrolling controls editor uses the saved Mint flight layout as its reset target and places optional debug actions at the bottom. Original and Recommissioned share the same logical cursor, scrollbar and transaction. Extra mouse buttons, four scroll directions, pad buttons, directional axes and hats can be captured. [Implementation and operation](CONTROL-SETUP.md) · [Build and verification (public measurements)](measurements/control-setup-20261108.json)

## 2026-11-08 — Reverted the HUD and menu bloom experiment

Local commit `6f901f7` restores the renderer and its tests to the traffic/shadow checkpoint `32ebc82`. The experiment reduced GPU time for the HUD, but the pooled 4K flight runs showed lower FPS on High and essentially level FPS on Extreme. The rebuilt executable matched the saved binary and passed all 123 registered tests. [Rollback verification](BLOOM-PERFORMANCE-20261108.md#rollback-verification)

## 2026-11-08 — Bloom filtering around HUD and menu emitters

The trial in commit `588acd7` bounded both filtering passes and additive composition to occupied interface regions. The 4K Mission 4 HUD previously paid to shade a rectangle spanning 93.2% of the display. High and Extreme saved 18.2% and 25.7% of HUD bloom GPU time respectively. Full-size multisample resolves and the original shader remain in use. [Current guide](SELECTIVE-BLOOM.md) · [GPU timing, flight, pixel equivalence and rollback](BLOOM-PERFORMANCE-20261108.md) · [Measurement record (public measurements)](measurements/bloom-performance-20261108.json)

## 2026-11-08 — Full-density traffic, vehicle shadows and measured 4K haze

Commit `fa59d16` reduces repeated work for traffic and city faces in the geometry bridge and OpenGL submission path. Commit `fb3605c` bounds flat shadow work to the caster footprint. Mixed-height receiver lists dominated the first High and Extreme spawn measurements. Commit `778eaf3` removes a masked stencil clear from each of their mesh and blocker batches. The controlled 36-caster fixtures were byte-identical in 16 image configurations. The two shadow implementations also produced identical full 4K RGBA world images in the frozen High and Extreme mission checks. All 123 registered tests passed in 32.40 seconds. On the final 4K Mission 4 flight, High went from 85.7 to 102.0 FPS. The comparison includes each preset, the user's Custom profile and separate whole-frame and GPU haze measurements. [Performance and rollback](TRAFFIC-SHADOW-4K-20261108.md) · [Measurement record (public measurements)](measurements/traffic-shadow-4k-20261108.json)

## 2026-11-07 — Modern controller default, PAL gunship movement and 4K preset measurements

Made the requested right-stick flight controls the default on the Xbox 360 and other mapped SDL pads. Replaced the C055 lateral velocity and its separate visual lean with the recovered PAL response and bank in the gunship transform. The installed release opened the physical pad; standard and reordered virtual mappings and a private Mission 4 flight exercised the actions. Checkpoints are `d3da0a7` for defaults, `231df61` for PAL evidence, `bdda780` for flight integration and `42fd0d2` for the differential oracle. All 123 regression tests passed in 32.65 seconds. The 4K tests retained the player’s Custom settings and recorded a separate Custom run. [Controller verification (reference)](HISTORICAL-REFERENCES.md#ref-521f9b8b3382) · [Strafe mechanics and rollback](WOJ-STRAFE.md) · [4K preset comparison](GRAPHICS-PRESET-PERFORMANCE-20261107.md)

## 2026-11-07 — XFCE Games menu entry

Repaired the hidden application entry, removed the desktop copy and verified a visible native launch. See the [menu repair and recovery instructions](MINT-XFCE-20261107.md#xfce-applications-menu-repair-7-november-2026).

## 2026-11-07 — Weapons of Justice gunship controls

Investigated the PAL disc, booted its button configuration screen and brought its two analog layouts to the native game. The adapter handles separate fire buttons through the PC weapon selector and adds modern controller mappings. The [current guide](NATIVE-CONTROLLER.md), [disc analysis](WEAPONS-OF-JUSTICE-CONTROLS-20261107.md) and [verification record (reference)](HISTORICAL-REFERENCES.md#ref-acf9deebc77f) cover the implementation, tests and rollback.

## 2026-11-07 — Recommissioned restored to the shared Mint SSD

Checkpointed the complete imported working state, rebuilt against the Mint ABI, restored the personal INI and save tree, and adapted private audio, controller tests and headless GPU validation. See the [implementation, recovery and test results](MINT-XFCE-20261107.md) and [machine-readable evidence (reference)](HISTORICAL-REFERENCES.md#ref-2818089b6e7a).

## 2026-11-07 — Stable distance range and precision

Repaired the original city pitch allowance leaking into the visible radius
while dome culling kept the shorter configured range. Switched distance
reconstruction from quantized depth to clip W for opaque, alpha and additive
world surfaces. Preserved current settings, saves and original culling/lighting.
See [implementation and validation](RADIAL-DISTANCE-REPAIR-20261107.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-56b809afc3ae).

## 2026-11-07 — Graphics style refresh after mission return

Repaired graphics style refresh reopening dormant mission archive handles,
causing “TEX resource unavailable” and poisoning later mission loads. The native
texture owner now retains source copies and replaces GPU images without original
archive access. Added overwritten-source, closed-archive and failed-upload
regressions. The user then reported missing weapon-wheel input: restored its
INI bindings and fixed Mouse Setup defaults clearing them. See [the report](GRAPHICS-REFRESH-20261107.md),
[current ownership guide](GRAPHICS-MENU.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-99158da28603).

## 2026-11-07 — Graphics slider, mouse, FOV and panel follow-up

Set the FOV default/maximum to 80/90, added compatible loading of old 91–100
values, preserved relative menu cursor motion and added click-and-drag numeric
sliders. Changed the panel to neutral black at about 50% opacity and removed the
FOV suffix. Haze was compared without changing its renderer, pending the user's
retest. See [the report](GRAPHICS-FIXES-20261107.md),
[current controls](GRAPHICS-MENU.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-0a1e6182be1b).


## 2026-11-07 — Graphics menu layout, original font and pointer refinement

Narrowed the transparent panel to the user's marked bounds, centred values and
slider groups between bounded arrows, and reused the accepted v4 native
interface glyphs. Restored the target cursor, hover feedback and one-click
save/cancel. Removed duplicate headings and footer descriptions. Corrected the
Original background's BGR555 channel interpretation against all 65,536 values
from the original upload loop. The final build passes all 123 regression tests.
See the [refinement record](GRAPHICS-MENU-REFINEMENT-20261107.md),
[current guide](GRAPHICS-MENU.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-d56045226132).


## 2026-11-07 — Expanded graphics menu, original billboards and fixed-size FPS

Implemented the approved scrolling Graphics Setup, semantic schema-2 settings,
quality presets, 4:3-baseline FOV and display Keep/Revert transaction. The user
selected Medium for the installed profile. HUD/menu changes refresh resources
without restarting; gamma/traffic/animation take effect on the next mission.
The final requested adjustments simplify V-Sync to Off/On, remove Racc from the
menu/INI/game and add gameplay-only Display FPS under More. FPS retains a fixed
24-pixel cell height across output resolutions. All 122 regression checks,
48 GPU AA/filter transitions and five FPS pixel cases pass; bounded private
game results and limitations are recorded in the
[implementation report](GRAPHICS-MENU-20261107.md). See the
[current graphics guide](GRAPHICS-MENU.md), [FPS guide](NATIVE-FPS.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-b686066f5a6b).


## 2026-11-07 — Expanded graphics menu review proposal

Prepared a [detailed graphics menu plan](GRAPHICS-MENU-PLAN-20261107.md), an
interactive review mockup using the existing artwork/fonts, and a separate
[proposed INI (reference)](HISTORICAL-REFERENCES.md#ref-09df8d8dc918).
The plan specifies twenty controls, cumulative presets, a larger scrolling
panel, staged saving, resolution recovery, missing renderer behavior and
combination/runtime testing. User decisions select Medium for the eventual
update, a 4:3 horizontal FOV baseline, Original HUD/menu presentation with the
Original preset, HD/Recommissioned for other tiers, six independent personal
preferences, and unchanged Extreme advert selection with a future Racc
follow-up. At that planning checkpoint the new INI was not consumable by the then-current
build. That planning phase changed no game code, live INI, original CFG,
executable or save. Implementation is recorded separately above.
See [review checks and their limits (reference)](HISTORICAL-REFERENCES.md#ref-d57ef537f0d3).

## 2026-11-07 — G-Police: Recommissioned naming

Named the native port **G-Police: Recommissioned** in the rebuilt game window,
launcher messages, installed shortcut, configuration comments and current
documentation. Existing paths, desktop ID, icon, settings values and saves are
preserved. The private silent X11 startup verified the exact title and normal
window-close exit; five focused tests and launcher preflight passed. See
[scope, compatibility and recovery](PROJECT-NAME.md) and
[validation evidence (reference)](HISTORICAL-REFERENCES.md#ref-57fa63899490). Historical
sign-offs and conversation archives retain their recorded identities.

## 2026-11-07 — Player-centred draw distance and matching haze

The user's video showed the distance boundary moving when the view rotated.
The native world pass now computes distance from the player's cached world
position, shares its spherical horizon with haze and removes original per-face
forward-depth darkening. Haze off retains radial distance fading. Settings and
saves are preserved. All 120 regression tests pass, including new GPU angular
invariance and boundary checks at 0/2/4 samples. See the
[implementation, performance method and limits](PLAYER-DISTANCE-20261107.md)
and [dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-6161541a2b8d).

## 2026-11-07 — Equivalent-output haze replay optimisation

Retained exact four-float positions instead of full material vertices, removed
replay primitives wholly outside the padded existing haze scissor, and packed
positions/indices into one upload without copying the positions again. The
40%–80% profile, original shader, dither, AA and draw distance are preserved.
All 120 tests pass; frozen/final GPU fixtures match byte-for-byte across 162
frames. Alternating-frame
dense benchmarks show about 2%–3% median pass savings; private Mission 4 total
FPS is essentially unchanged. Separate-upload and shader-shortcut experiments
were not kept. See [implementation, measurements and limits](WORLD-HAZE-20261106.md#equivalent-output-optimisation--2026-11-07)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-617c7e512edf).

## 2026-11-07 — Lower haze to the 40%–80% dome band

Adjusted the shared atmosphere base and transition span so haze begins at 40%
of dome height and reaches maximum density at 80%. The native build and both
focused haze model/source-integration tests pass; gameplay and performance were
not remeasured. See the [height-profile explanation](WORLD-HAZE-20261106.md#lowered-height-profile--2026-11-07)
and [build evidence (reference)](HISTORICAL-REFERENCES.md#ref-263a60e6f8d3).

## 2026-11-07 — Extreme menu return and automatic crash context

Reproduced the reported return-to-menu abort on TEX `graph8`: the native
resource-copy owner had 4,096 occupied entries and one active lease. Reuse now
recycles eligible dependency copies within that existing bound, preserves every
active lease and published texture-descriptor revision, and gives recycled
identities new revisions. Extreme stays enabled. The preserved old implementation
fails the new exhaustion regression; the repair passes sanitizer checks and
all 120 regression tests. The final private Mission 4 exit reaches the campaign
menu without a native failure, with silent audio and owned cleanup verified.

Crash reports now retain timestamped transitions, graphics/mission state,
registration context and exact resource-cache failure details. Synthetic signal,
worker, overflow, long-report and launcher-summary checks pass. The original
Extreme billboard table replaces the sumo family, explaining the absent raccoon;
no artwork or saved option was changed. See the [complete repair and limits](MENU-RETURN-CRASH-20261107.md),
[crash guide](CRASH-REPORTING.md) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-6dca211fef9a).

## 2026-11-07 — Extreme animation and graphics option audit

Corrected the native legacy-memory capability to 16 MiB so Extreme/V_HIGH selects
its authored explosion, scenery and cockpit resources. Lower tiers remain distinct.
The broader audit found gamma-dependent bloom identity loss; exact original gamma
variants now retain the reviewed gains/masks without changing uploaded pixels.
Saved INI/CFG hashes are unchanged. Validation includes the final 120-test suite,
original consumer regressions, real GPU sampler queries, all four presets in
private Mission 4, Extreme in Mission 35, and 55,230 archive/gamma cases. Shared
emitters remain classified across three live gamma levels. This is focused Linux
acceptance, not campaign completion or a performance guarantee. See the
[current guide](GRAPHICS-OPTIONS.md), [bloom implementation](SELECTIVE-BLOOM.md)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-9fdce45d365a).


## Animated Textures option assessment — 2026-11-07

Traced all four original animation-detail choices through CFG, menu capability
limits, mission model substitutions, explosion variants and cockpit resources.
The native capability callback currently reports zero at the legacy memory
field, causing every requested tier to take the Low setup path despite the
saved V_HIGH choice. Source-extracted capability execution and isolated OEM
probes confirm the mismatch and intended selections; no repair or live test
was performed. See [the assessment](ANIMATED-TEXTURES-20261107.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-e99ca9805c6b). Runtime files, settings,
saves and original assets were not changed by this investigation.

## 2026-11-07 — Building-top haze coverage and colour banding

The user's later recording exposed a camera-projected/raw-distance mismatch
and opaque city geometry drawn before haze preparation in the recursive dome
branch. Preparation now begins at `4719AF`; projected fade endpoints match the
actual culling domain. Static sub-code-value dither reduces RGB8 bands without
extra images or passes. Haze height, authored colours, INI range and saved AA
are retained. Material batching respects the haze flag.

All 118 tests pass, including scaled-distance, coverage, dither and migration
regressions. Private Mission 4 pixel tracing confirms previously missed building
coverage; those expensive diagnostics are absent from the final binary. The
saved-2× synthetic composite measures 0.578 ms versus 0.568 ms for the preserved
previous build. The final repeated Mission 4 run is 42–48 FPS versus 44–54 for
the previous build; the earlier final run was slower, so the report retains all
windows and distinguishes shader cost from newly covered geometry. All 13 save
files are unchanged, and an external live bloom-strength edit to 70 is preserved.
See the [current implementation, runtime coverage and limits](WORLD-HAZE-20261106.md#building-tops-and-colour-bands--2026-11-07)
and [third-refinement evidence (reference)](HISTORICAL-REFERENCES.md#ref-3b154deb88ed).

## 2026-11-06 — Haze coverage replay and spanning-polygon culling

The user reported smaller remaining segments and a frame-rate gap to vanilla
following the first haze refinement. Four original face families rejected whole
polygons at their average depth; 35 guarded lifted copies now retain a spanning
face until its nearest vertex reaches the active far boundary. Original fade
arithmetic remains bounded and the user's distance/AA preferences are unchanged.
Opaque haze now replays captured coverage against scene depth with a stencil
mask, removing the multisampled depth-reading shader and its target requirement.

All 118 tests pass, including new sloping-plane, cutout, overlap, checked cull
and source regeneration cases; ASan/UBSan model/cull checks also pass. At
3200×2000 the paired 2× GPU composite falls from 3.86 to 0.54 ms (resolve-inclusive
4.64 to 1.77 ms). The 0× composite costs 0.28 ms more, recorded as a tradeoff.
Private Mission 4 windows are 39–43 FPS versus 40–45 with vanilla in the same
final build/settings. The exact user route and broad campaign remain unverified.
All 14 protected save/settings files are unchanged; owned private processes
were cleaned up. See [implementation and limits](WORLD-HAZE-20261106.md) and
[exact build, checks and timings (reference)](HISTORICAL-REFERENCES.md#ref-531d39ccf73f).

## Traffic density and capacity assessment — 2026-11-06

Verified the saved native profile is High and traced its 120-per-family ambient
budgets together with 400 shared collision slots. Isolated original-code probes
confirm all profile-byte cases, the original construction-loop family asymmetry,
quadratic collision-table storage and an unsafe full-slot constructor store.
The [assessment](TRAFFIC-DENSITY-20261106.md) explains regional reductions and
proposes a bounded 125% experiment only after capacity/exhaustion handling and
private gameplay measurements. [Evidence (reference)](HISTORICAL-REFERENCES.md#ref-c83ccebd8066)
separates stubbed original-code slices from runtime acceptance. No game launch,
runtime implementation, settings or save changes were made.

## Raised haze, draw-distance boundary and GPU cost — 2026-11-06

The user recording exposed low heavy haze, segmented geometry disappearance and
poor frame rate. Raised the layer to 60–90% of each dome's authored height and
matched its finite background to the active camera's configured fade boundary,
including the atmosphere-mode safety gap. Replaced the depth copy with shared
scene attachments, added one-submission MSAA sample shading and conservative
clear-air bounds. See [implementation and limitations](WORLD-HAZE-20261106.md)
and [measurements and validation (reference)](HISTORICAL-REFERENCES.md#ref-7d9f5beb0750).

## World-anchored dome haze and direction correction — 2026-11-06

Replaced the camera gradient with a common active-dome height/distance atmosphere
using original RGB, without editing mission assets. Corrected the initial density
orientation after the user reported it was flipped: air now becomes denser upward.
Preserved the original Haze option, Lensflare independence, guest horizon state,
MSAA edge coverage, transparent-effect ordering and cockpit/UI isolation. See
[the implementation guide](WORLD-HAZE-20261106.md) and [validation evidence (reference)](HISTORICAL-REFERENCES.md#ref-a84f787e9561).

## Global bloom shortcut — 2026-11-06

Moved G out of flight controls into the focused native window event path. Menus, pause screens and playback now share the same session switch, with operating-system repeat suppressed and short taps retained until frame start. Original text input still receives G. See [implementation and recovery](SELECTIVE-BLOOM.md#global-g-toggle--2026-11-06) and [validation evidence (reference)](HISTORICAL-REFERENCES.md#ref-b91426d0a3a2).

## Haze scope correction for dome loading — 2026-11-06

The user clarified that destination domes are unloaded and invisible until entry.
The [revised report](HAZE-MAP-APPROACH-20261106.md) removes cross-gate atmospheric
integration from the current target. Per-dome height fog with active-scene lifecycle
handling is moderate work; explicit local bounds are optional. Earlier cross-gate
examples and the associated regional estimate are superseded. Documentation only;
the loading constraint is user-provided, not a new runtime trace.

## Selective HUD/menu bloom — 2026-11-06

Implemented the requested interface treatment with separate source gains, core-only emission and a fresh post-world mask. Menu cache identity and repeated-frame composition prevent accumulated glow. Explicitly covered the vector HUD text path and native debug-menu text. See [the current guide](SELECTIVE-BLOOM.md#hud-and-menu-selection--2026-11-06) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-9eb237dc4007).

## Map-anchored haze study — 2026-11-06

Expanded the report with a side-by-side flight scenario, rendering and authoring
costs, and the distinction between density models, regional bounds and volumetric
lighting. Bounded height fog is the recommended eventual target; clouds and shafts
remain optional proposals. Documentation only; no new runtime claims.

The [completed approach report](HAZE-MAP-APPROACH-20261106.md) confirms stored
red, olive and cyan region RGB values in original Missions 1, 2 and 4, explains
player-region selection, and proposes height-dependent atmosphere followed by
bounded regional volumes. A full map editor is not required. This is source and
asset analysis only; no renderer or settings changed. See [extraction evidence (reference)](HISTORICAL-REFERENCES.md#ref-8d6a0c0d943f).

## Softer bloom spread — 2026-11-06

Widened the compact selective filter by 40% at the user's request, retaining normalized weights, the two-pass budget and the crash repair. Updated the work bounds with the same radius. See [the guide](SELECTIVE-BLOOM.md#softer-wider-spread--2026-11-06) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-b03906f1d6fe) for checks and limits.

## Scaled-source normal-play crash — 2026-11-06

Diagnosed the reported SIGABRT from the preserved normal-play crash log. A pre-existing source-containment guard rejected a valid negative texture coordinate. Repaired both scaled callbacks without changing bloom or user settings. The [renderer guide](NATIVE-QUAD-FAMILY.md#signed-scaled-source-crash-repair--2026-11-06) explains the bounds, original-code equivalence, sampler limitation and recovery; [evidence (reference)](HISTORICAL-REFERENCES.md#ref-7b2c434108bc) records the failing regression and subsequent checks.

## Mission 4 traffic concentration investigation — 2026-11-06

Investigated the user's heavier-traffic observation near the first gate. Fresh
Mission 4 extraction and 13,888 isolated map lookups establish relevant road
types, gate positions, region controls and authored actors. Further original-byte
probes verify spawn eligibility, occupied-cell rejection, candidate enumeration,
absolute steering targets and deterministic route scoring. The [report](TRAFFIC-DISTRIBUTION-20261106.md)
separates confirmed mechanisms and synthetic heading frequencies from unmeasured
live traffic. [Evidence (reference)](HISTORICAL-REFERENCES.md#ref-673236b07673) retains
inputs, checks and limitations. Original archives remain hash-identical; no game
launch, runtime code, configuration or save change occurred.

## Map authoring, editor residue and AI visualisation — 2026-11-06

Documented the resource/mission assembly pipeline and separated surviving debug
tools from unproven map-authoring functionality. Extracted Mission 1/2 regions,
gate descriptors, authored placements, explicit points and resource membership;
27,776 isolated original tile lookups establish static terrain/traffic codes.
The [report](MAP-AUTHORING-AND-AI-VISUALISATION-20261106.md) explains a read-only
atlas, traffic decision views, combat/event traces and observation safeguards.
The interactive atlas passes offline data/logic checks; browser preview access
was blocked, so visual acceptance is not claimed. The [evidence (reference)](HISTORICAL-REFERENCES.md#ref-1fde1f5d7445)
records scope and preservation. No game launch, normal build, gameplay source,
configuration or save change was made by this investigation.

## 2026-11-06 — Complete bloom source and plain-light audit

Expanded reviewed selection to 1,758 texture entries and all four dome grids,
including later city windows, vehicle lamps and complete reviewed animation
families. Added model-scoped plain emission through linked/indexed/clipped paths,
following the OEM loader's palette remapping. Corrected the gate that suppressed
dim/tinted emitters. The [current guide](SELECTIVE-BLOOM.md#complete-source-and-draw-path-audit--2026-11-06)
explains source ownership, masks, routing, failure policy and maintenance; the
[audit evidence (reference)](HISTORICAL-REFERENCES.md#ref-7ef2742b6cbf) records final build, source,
GPU and private gameplay checks. Settings, saves and original assets preserved.
Earlier limited coverage reports remain historical. Full campaign playthrough,
other drivers and Windows remain separate acceptance work.


## Expanded traffic and SetMood report — 2026-11-06

Expanded the AI study with [a self-contained report](TRAFFIC-AND-SETMOOD-REPORT-20261106.md)
on traffic ownership, intersection scheduling, variable millisecond intervals,
render-dependent sensing, range/population policy and staged improvements.
Twenty-two original-byte arithmetic cases confirm threshold and timing behaviour.
A fresh SetMood argument census finds only scalar 0/1/2, no explicit NPC target,
and 274 authored records in 33 scripts (242 in 27 campaign missions). Twelve
original-byte dispatch cases never read the scalar and write only frame-local
bookkeeping. Encounter-context associations do not establish its intended purpose
or an NPC mood system. The [evidence (reference)](HISTORICAL-REFERENCES.md#ref-e0113a635dd3)
separates new probes from historical results. No gameplay launch, runtime source,
normal executable, configuration or save change occurred.


## NPC AI probe and improvement assessment — 2026-11-06

Traced original mission orders, group/side targeting, firing gates and ambient
traffic. A fresh archive census covers 51 scripts including all 35 campaign
missions; SetMood has 242 authored campaign occurrences but a no-op command
branch. Isolated original logic passes 28 order and 163 group-selector cases;
nine original-byte spread executions confirm negative offsets on every vector
axis before normalization. Source tracing also links stopped-traffic sensing to
animation-derived heading. The [detailed assessment](NPC-AI-STUDY-20261106.md)
ranks telemetry, simulation-owned heading, optional aim correction and constrained
target/traffic improvements, with compatibility and gameplay acceptance gates.
See [evidence and limits (reference)](HISTORICAL-REFERENCES.md#ref-c2f49503a031). No game launch,
normal build, gameplay source, setting or save change occurred.


## Bloom coverage correction — 2026-11-06

User screenshots established partial window/light coverage and unchanged exhaust. Runtime textures differed from archived art by the lowest RGB6 step, breaking exact fingerprints. Canonicalized only decoded RGB 0/4 for identity, preserved alpha/other colour data, and added six reviewed high-rise masks. The old matcher fails the new tracer regression; all 115 CTests and GPU checks pass. Private external-view off/on confirms a visible result. See [cause, implementation and limits](SELECTIVE-BLOOM.md#coverage-correction-from-user-comparisons--2026-11-06) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-112cc815df0f).


## Bloom keyboard toggle — 2026-11-05

Added G, checked unassigned in the current saved keyboard/INI/strafe mappings, as a release-gated session toggle. Startup enablement is independent of strength, so startup-off can toggle on at the selected 0–100 intensity. Holding, menu and focus transitions cannot retrigger it. See [guide](SELECTIVE-BLOOM.md#g-toggle--2026-11-05) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-20716eb0bd19).


## Selective bloom implementation and comparison — 2026-11-05

Implemented selected-image emission with masked windows/lamps, ordered world
visibility and a compact halo before cockpit/HUD. The broad prototype and compact
version were compared with no bloom on one captured world frame; compact replay
matches the live capture exactly. The final compact pass limits work to source
bounds. Defaults are Enabled=true / Strength=35. All 114 CTests and focused GPU
cases passed; private Mission 2 evidence remains bounded. See the
[complete guide and recovery](SELECTIVE-BLOOM.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-9049ad25eb99). The assessment below records
the earlier documentation-only checkpoint.

## Untextured facade shadow occlusion — 2026-11-05

Routed all six untextured polygon adapters through the established projected
world-material path. Opaque faces now write depth and enter shadow collection;
blended faces retain non-writing depth tests, with cockpit/menu policy preserved.
Bound-owner and GPU regressions fail with the old adapter and pass with the fix;
the ordinary suite passes 114/114. See [implementation and recovery](NATIVE-POLYGON-VARIANTS.md#world-depth-and-shadow-occlusion--2026-11-05)
and [Mission 4 evidence (reference)](HISTORICAL-REFERENCES.md#ref-8570fc77f60b).

## Selective world bloom assessment — 2026-11-05

Assessed a separate emission attachment for original luminous effects, lights,
billboards and masked building windows, followed by a restrained blur before
cockpit/HUD rendering. The [assessment](SELECTIVE-BLOOM-ASSESSMENT-20261105.md)
records inspected source, proposed selection/visibility rules, memory cost,
shadow/smoke interactions and validation requirements. Window/light coverage
still requires an asset audit. Documentation only: no implementation, build,
gameplay launch or configuration change.

## Stencil shadows before effects — 2026-11-05

Deferred blended world packets until the complete stencil pass, preserving their
relative order and solid depth testing. Original effect assets and simulation
remain active. Added dispatcher and GPU order/occlusion/lifetime regressions.
All 114 CTests and six hard/soft GPU cases passed. Private Mission 2 firing and
F4 off/on checks completed with owned cleanup; normal saves and INI hashes are
unchanged. The exact supplied explosion view remains unverified.
See [implementation, limits and rollback](SHADOWS.md#shadows-before-world-effects--2026-11-05)
and [test/build evidence (reference)](HISTORICAL-REFERENCES.md#ref-4f08bac6993f).

## Chunkier HUD digits and adjustable phosphors — 2026-11-05

Added fuller segmented numerals with a tighter halo and independent startup
controls: Remastered=true and PhosphorIntensity=75. Intensity0 retains exact
clean remastered artwork/layout;100 strengthens glow and emitted light. Legacy
Phosphor files remain compatible with explicit new-key precedence. GPHUD004
holds clean/phosphor planes and compacts to one plane after startup blending.
Cockpit, excluded symbols and unrelated settings are preserved. See [design,
controls, tests and recovery](HUD-PHOSPHOR.md#digit-weight-and-independent-intensity--2026-11-05)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-5413066c1450).


## Weapon-effects work cancelled and reverted — 2026-11-05

Restored the exact pre-task executable and live INI at the user's request.
Removed replacement emitters, engine/renderer integration, the G shortcut and
Effects settings while preserving unrelated work. Source restoration hashes,
all 11 normal saves and baseline assets verified; build metadata regenerated.
No new build or gameplay launch followed cancellation. See
[rollback verification](WEAPON-EFFECTS-REVERT-20261105.md) and
[dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-c4231b5908d8).

## HUD text artifacts and health centring — 2026-11-05

Corrected shared-atlas phosphor bleed with independently rendered, padded cells
from the exact reviewed glyphs. GPHUD003 carries source/export rectangles and
measured unfiltered core bounds; the renderer centres health numbers using
visible strokes. Preserved warning placement, cockpit, all 47 gauge pixel
payloads, original sources and settings. Real-font GPU tests, eight focused
CTests and private Mission 2 pause/resume pass. Independent source and capture
review found no actionable issue. See [implementation and recovery](HUD-PHOSPHOR.md#text-isolation-and-visible-health-centring--2026-11-05)
and [dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-98081c0d9997).


## Marked HUD layout — 2026-11-05

Applied the user's annotated placement request: radar body and contacts at 80%,
heading arrows translated independently with original size retained, shield
digits at 85% centred on their ring, and 4%-of-height corner margins for the
shield, altitude and weapon displays. The existing Phosphor switch owns the
layout. Cockpit, outer arcs, crosshair, target symbols, pack and INI are preserved.

Five audited original HUD groups supply copied draw packets to a bounded layout
pass; transformed copies replay in order with their materials and individual
phosphor scope. No game state or original source coordinates are changed.
Four focused CTests, both private GPU fixtures and integration idempotence /
unknown-boundary refusal passed. Final private Mission 2 at 3200×2000 confirms
the marked layout and crosshair through pause/resume, with owned cleanup.
An independent subagent review found that the low-shield CRITICAL warning
shared the digit atlas and would be incorrectly included in number centring.
Both original numeric calls now have explicit scopes. A same-atlas warning
fixture verifies that digits centre independently while warning size and
vertical placement are preserved, with horizontal clipping prevented. The
subagent reviewed the correction and found no further actionable issue.
The first fixture's invalid atlas and first candidate's shared marker alignment
are retained as diagnostic history. Alternate craft, weapon sets, resolutions,
Windows and performance remain unverified. See [layout implementation and
recovery](HUD-PHOSPHOR.md#marked-layout-changes--2026-11-05) and
[exact-build evidence (reference)](HISTORICAL-REFERENCES.md#ref-a55aef1626fc).


## Original effects and replacement feasibility — 2026-11-05

Completed a static OEM asset/source investigation for a faithful real-time effects
upgrade. The bounded inventory includes 282 candidate SHPs and 281 decoded TEXs,
with 277 parsed shapes, palette/bitmap sharing, reference sequences, source
hashes and an original-art contact sheet. Traced the descriptor-driven visual
constructor, scheduled lifetime/callback handling, fragment emission and native
renderer integration precedents. No game launch, rebuild, settings/save change
or effect replacement was performed. Five physical missile/bomb shapes remain
outside the mesh parser; exact weapon/emitter mapping and live appearance/timing
remain future prototype checks.

See [the assessment](EFFECTS-STUDY-20261105.md) for per-family techniques,
style criteria, depth/transparency/replay constraints, staged effort estimates
and [local evidence (reference)](HISTORICAL-REFERENCES.md#ref-8302fbea75ab).
The earlier smoke/AA work is correctly distinguished as a performance
optimization preserving appearance, not a previous smoke-quality upgrade.

## Crosshair restored with phosphor enabled — 2026-11-05

The initial phosphor rectangle conversion discarded the original crosshair's
thin irregular polygons. Added a four-edge rectangle eligibility check;
unsupported quads retain their original geometry and blend state. Their strokes
use the original appearance while the texture pack, eligible phosphor shapes,
transparent radar and INI switch remain active. Cockpit, pack and settings are
unchanged.

Three focused CTests and both private GPU fixtures passed. The added regression
compares complete enabled/disabled images for vertical, reversed and skewed
thick lines, with 80 lit pixels. Private Mission 2 flight at 3200×2000 shows the
crosshair before and after pause/resume; private audio and child cleanup passed.
Alternate reticles/craft, all missions and Windows remain untested. See the
[correction and ownership](HUD-PHOSPHOR.md#crosshair-correction--2026-11-05) and
[build-specific evidence (reference)](HISTORICAL-REFERENCES.md#ref-456a647935d9).


## Phosphor HUD installation and radar transparency — 2026-11-04

Installed the 49 reviewed HUD textures, including smoothed aradar02, plus local
phosphor rendering for the original reticle and weapon bar. Exact original
resource identities select the replacements; cockpit assets and geometry,
menu fonts and the four excluded target symbols retain their previous paths.
Added `[HUD] Phosphor = true` to the schema, template and normal INI; setting
it to `false` and restarting restores the previous HUD and configured vector
text. All prior INI values are preserved.

The first full texture candidate incorrectly used ordinary alpha for additive
radar draws, obscuring the world. Following the user's screenshot, restored
additive destination blending with fractional source coverage and preserved
the original mode's ignored vertex-alpha behavior. A GPU regression verifies
that background RGB (20,30,40) survives and receives the 110 green core.

Eight focused CTests and two private GPU fixtures passed. The final installed
build reached Mission 2 at 3200×2000 and retained transparent radar rendering
through time-stop, pause and resume. A separate preceding-build flight verified
the disabled INI path. Owned processes and private audio were cleaned up;
original archive and protected cockpit/menu-font hashes match. These are
bounded Linux results, without campaign-wide, Windows or performance claims.
See [implementation, settings and recovery](HUD-PHOSPHOR.md) and
[build-specific evidence (reference)](HISTORICAL-REFERENCES.md#ref-c1b47a373532).

## Audio rollback and briefing rotation — 2026-11-04

Removed the requested 44,100 Hz effects extension after the user reported
high-pitched sound and then requested rollback. Two original sound-start
paths had been missed by its normalization; the earlier fixture did not cover
them. Restored all fifteen original seams and 22,050 Hz maximum/default in
Sound Setup, templates and the current profile. Music already used 44,100 Hz
stereo and remains independent. Historical results are retained and marked
superseded; see [current audio behaviour](AUDIO-SETTINGS.md).

Fresh-launch Mission 1 briefing at actual 22,050 Hz matches original waveform
excerpts at 3/10/20/40/55 seconds with a constant capture offset, completes its
59.33-second source duration, then reaches flight and cannon firing. The user's
reported residual fast audio at 22,050 is not reproduced after restart;
a pending menu choice leaving the former mixer at 44,100 is a plausible cause,
not verified history of their session.

The separate briefing model callback still added a fixed angle per frame.
It now shares the loadout elapsed-time algorithm with its own clock state;
private measurements are about 58.6 degrees/second with the briefing overlay
showing 354 fps. All 113 CTests, focused sanitizers, integration idempotence
and unknown-seam refusal pass. See [rotation ownership and limits](LOADOUT-SPIN.md)
and [dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-8ed2a876dc77). Normal settings
other than the requested rate and original media are preserved. This is a
bounded private Mission 1 result; Windows and other briefings remain untested.


## 2026-11-04 — Reconstructed native menu fonts

Integrated the reviewed metallic v3 and interface v2 lettering through bounded exact-identity texture replacements. Preserved original menu geometry and colour behaviour, and replaced the old paired word shadows with the v3 glyph shadows. See [implementation and rebuild guide](FONT-RECONSTRUCTIONS.md) and [validation record (reference)](HISTORICAL-REFERENCES.md#ref-ae7935dd393c).


## 44,100 Hz audio default — 2026-11-03

Sound Setup now cycles 11,025 / 22,050 / 44,100 Hz. The new default is active
in the shipped settings and local play profile. The extended original CFG
codec preserves the selection; mixer pitch normalization retains source timing
and the original 11/22 kHz sample data. Auditing original files found 776 mono
effect/speech payloads and ten 44,100 Hz stereo music tracks; originals remain
unchanged. See [audio settings and source formats](AUDIO-SETTINGS.md).

All 113 CTests pass, including original-code sample loading, 8,072 pitch cases,
CFG round trips and integration guards; the focused sanitizer run also passes.
Private silent tests verify the menu, saving/reloading, Mission 1 flight and
weapon firing at 44,100 Hz stereo, and a separate normal window close exiting
0. This is bounded runtime evidence, not full-campaign or Windows acceptance.
See [dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-a47e6b09f382). Rollback copies
and the one-field profile migration record are under
`local/audio-rate-20261103/`.

## Height-locked submenu framing — 2026-11-03

The submenu's close view now scales only with output height, so changing aspect
ratio never changes its vertical coverage or the equal bezel above and below.
Screens narrower than the 4:3 opening crop equal amounts at the sides. The
main-menu and FMV anchors keep their existing framing rules. The pure test
passed 108,369 checks over thirteen shapes and ten simulated refresh rates;
four focused CTests passed. A private 1200×1600/60 Hz Sound Setup capture
confirms the vertical framing and side crop with complete owned cleanup. See the
[current geometry and limits](CRT-PRESENTATION.md#height-consistency-across-screen-shapes--2026-11-03)
and [validation evidence (reference)](HISTORICAL-REFERENCES.md#ref-a91f25983cca).

## Load Mission and Training submenu zoom — 2026-11-03

A private check found that Load Mission and Training retained the main-menu
background and descriptor, so the first submenu classifier left them at the
wide view. Both set the original active-panel pointer when opened. The
classifier now requires that pointer to be clear for the wide main menu.
Private 3200×2000 captures confirm both pages zoom to the centred close view
and Cancel restores the wide view. The three focused renderer tests pass.
The existing CRT INI switch and live settings are unchanged. See the
[updated presentation guide](CRT-PRESENTATION.md#submenu-framing-update--2026-11-03)
and [run evidence (reference)](HISTORICAL-REFERENCES.md#ref-e80a156ffb0b).

## Symmetrical submenu camera zoom — 2026-11-03

Options and other pre-game pages now zoom from the main menu's full-monitor
view to a centred close view with equal bezel above and below the glass.
Nested pages retain that distance; returning to the main menu pulls back.
Camera movement and environment fading are independent, keeping reflections
and room light visible throughout menu navigation while preserving standalone
FMV fades. The FPS overlay remains at the outer top-right. The existing master
CRT switch, live INI and ordinary saves are preserved.

All 112 native CTests and the eleven-resolution GPU matrix pass. Private
3200×2000/120 Hz captures verify Options, Sound Setup and return to main;
1920×1080/60 Hz captures verify Mission 2 briefing/loadout and gameplay bypass.
Timing and symmetric framing are also checked at ten simulated refresh rates.
Physical panel appearance and full campaign coverage remain outside these checks.
See the [current guide](CRT-PRESENTATION.md#submenu-framing-update--2026-11-03)
and [build/test evidence (reference)](HISTORICAL-REFERENCES.md#ref-a9b63218f94b).

## Combat polygon correction — 2026-11-03

The linked textured decoder now follows the original endpoint and texture-coordinate
selection for disconnected or repeated edge endpoints, addressing the reported
Mission 4 first-shot polygon rejection. Memory, cycle and capacity guards remain.
See the [implementation and validation](NATIVE-TEXTURED-VARIANTS.md#combat-edge-stream-correction--2026-11-03)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-1fb1b92fd497), including the exact-encounter
reproduction limit. Haze and Lensflare remain enabled.

This is a chronological ledger. Start with the [documentation index](README.md), [current baseline](NATIVE-BASELINE.md) and the relevant current feature guide. The [documentation policy](DOCUMENTATION.md) requires readable implementation explanations alongside this dated history. Old plans, test counts and settings below remain historical evidence.

## Raccoon billboard rotation synchronization — 2026-11-03

The supplied video exposed abrupt changes caused by the independent six-second
picture timer. The renderer now changes the next picture only when all eight
original strips have settled on the emblem face, then holds it through the
complete next sumo-face appearance. Both the base sumo texture and its ATX
frames qualify; the actual Mission 4 gate billboard uses the base texture.
`[Billboards] Racc=0|1` and the live INI are unchanged. All 112 CTests pass.
Private Mission 4 frame sequences show alternating complete appearances and
an eight-second time-stop/resume check, with owned cleanup complete. These
sampled captures do not establish all-mission or Windows acceptance.

See the [current implementation guide](RACCOON-BILLBOARD.md) and
[build, test and runtime evidence (reference)](HISTORICAL-REFERENCES.md#ref-c602b4a0f66f).

## CRT monitor menus and whole-screen FPS — 2026-11-03

The normal native launch path now uses the supplied monitor/room as a frontend
environment. High-resolution artwork receives a mild curved, 480-line SDR
CRT treatment with brightness-dependent beams, resolution-aware phosphor detail,
neutral lamp reflections and content-coloured bezel light. Height fixes the
room scale; aspect ratio determines horizontal cropping, with black beyond
the source's faded outer edges. Movies use a standalone height-fitted 4:3 CRT
view and time-based zooms. Loading follows the preceding presentation, and
gameplay/pause bypass all CRT effects. The existing FPS counter is also drawn
at the top-right of the complete screen in menus, after composition. Idle
retained menus can show 1–2 FPS; that is actual presentation rate, not rendering
capacity. An active 3200×2000 menu capture shows 202.4 FPS with VSync off.

The [implementation guide](CRT-PRESENTATION.md) explains research choices,
optics, geometry, mode transitions, original relative-input ownership, cache
invalidation, GL lifetime, performance and recovery. The
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-bb3336e1f2f7) identifies the installed binary
`951028e114e34f7847970f3955d5099109501869b5482a61a3b8cddb0975145e`,
preserved asset hashes, private runs and limitations. The whole presentation
can be disabled with `[CRT] Enabled=false` and a restart. The live INI gained
only that section and a comment; its preceding bytes and ordinary saves are
unchanged. Baseline binary, INI, source and HLE files are retained under
`local/crt-monitor-20261103/baseline/`.

Validation includes 106/106 full-suite CTests and the new asset identity CTest
separately, 90,999 state/geometry checks with ASan/UBSan, exact framework patch
replay, and eleven Intel GPU resolutions from 640×480 to 4K/ultrawide. The GPU
fixture checks real presentation of unchanged-source camera motion, settled
reuse, neutral black/reflections, coloured spill, FPS location and exact
gameplay/disabled pixels. Its complete simple-frame timing at 3200×2000 was
3.939 ms, not incremental CRT overhead or a game FPS claim.

Private 60/120/144 Hz sessions show main/options menus, briefing, rotating
loadout, later FMV, flight, pause/resume, return to menus and the INI-off path.
The successful mouse selection uses sustained original relative movement;
absolute test warps and one-shot activity were not valid selection evidence.
The 162-second natural launch run completed INTA and continued into INTH, so
natural completion of every startup video is not claimed. All final owned
native/audio processes were cleaned up. Direct movie-to-loading retention is
state/GPU-tested, while full campaign transitions, physical panel appearance,
normal Quit Game acceptance on this build, other GPUs and Windows remain
unverified. Earlier failed/tentative tests remain recorded separately.

## Offscreen orientation and hard-shadow default — 2026-11-03

The original animation runner skipped invisible vehicles even though the native
shadow collector refreshed their transforms. Three animation/expiry reads now
allow catalogued live shadow vehicles within the selected draw distance to keep
animating. The helper resolves the original spatial component to its drawable
model, then applies source, owner and current-position checks. It leaves real
visibility and mesh culling unchanged, and uses the original animation tick.
Demo recording captures the effective decision at existing IDs 51–53; replay
uses that recorded bit independently of its spectator view. The
[current guide](SHADOWS.md) and [dated report](SHADOW-ORIENTATION-20261103.md)
explain the cause, component relationship, conservative range, traffic/replay
semantics, intermediate findings and remaining boundaries.

Hard edges (`SoftnessPixels=0`) are now the parser/template default; the live INI
already selected zero and remains byte-identical. Positive widths 1–512 remain
experimental/debug only, with opacity 179 unchanged. The final build passes
104 CTests and live configuration validation. A private 105-second session shows
changing matrices at invisible animation queries, renders hard offscreen aircraft
shadows, and records/replays a 35.001-second clip to its end without a mismatch.
All owned native/audio processes and private runtimes were removed. Normal save
and INI hashes are unchanged. No rendering-cost test was run. The
[evidence record (reference)](HISTORICAL-REFERENCES.md#ref-b8b553616d9e) preserves identities,
logs, sampled-pose limits and the earlier unsuccessful diagnostic candidates;
full campaign, Windows and final user visual acceptance remain open.

## Custom GPU shadow widths — 2026-11-03

`[Shadows] SoftnessPixels` now accepts any integer 0–512: 0 selects hard edges,
6 retains the prior soft appearance, and the live file selects 12 for the first
trial. Other positive widths use full-resolution separable GPU Gaussian filtering
with an R16F intermediate. Original coverage/depth/owner rules, opacity 179,
straight-down projection, draw distance and F4 remain intact. The
[current guide](SHADOWS.md) explains configuration, data flow, precision, storage
and limits; the [dated report](SHADOW-WIDTHS-20261103.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-dc940b183c65) preserve validation details.

The build, 104 CTests and 30 GPU correctness cases pass, covering requested widths,
custom odd values, zero and the 512 boundary at 0/2/4 samples. Private gameplay
loads width 12 and shows F4 off/on. The private compositor again aborted during
owned termination after captures; its native child and private audio processes
were removed. The initial candidate's missing-artwork startup failure is retained
alongside the corrected private packaging. User settings other than the new key
and normal save hashes were preserved. Rendering-cost checks were explicitly
excluded, so no benchmark or performance comparison was run. Visual acceptance,
all gameplay overlaps, live resize and Windows remain unverified.

## Shadow performance interpretation — 2026-11-03

The user reported improved performance after the six-pixel feather revision.
Reviewing existing benchmark records found small mixed changes against the
three-pixel checkpoint, with variation also present in the hard control. This
does not establish a speedup caused by widening the filter. The final hard/soft
comparison still measures additional work for feathering. The
[dated shadow report](SHADOW-FEATHER-20261103.md#interpreting-the-reported-performance-improvement)
records the comparison and separates earlier GPU rewrite savings from possible
scene, presentation and system-load effects. This was a source/evidence review;
no code, settings or runtime tests changed.

## GPU edge feather and 70% opacity — 2026-11-03

The native GPU shadow path now softens only a six-pixel band at the outline,
using a reusable full-resolution coverage mask and a GPU filter. Flat coverage
writes the mask in its existing draw; volumes copy their completed stencil union.
Final exact receiver depth and stencil still prevent outward spill. The shared
opacity is now 179/255 (approximately 70%) in the live file, template and parser,
covering hard, feathered and retained CPU modes. Other user settings and saves
are preserved. F4 remains the session toggle; `GP_SHADOW_FEATHER=0` is the hard
GPU diagnostic. Independent resolution/width settings are not exposed.

The final build passes 104 CTests and all hard/soft GPU fixtures at 0/2/4 samples.
Private 3200×2000/MSAA2 captures verify F4 off/on and rendering. Final owned cleanup
returned compositor exit 0 with the native child and private audio runtime removed.
An intermediate three-pixel candidate's compositor teardown fault remains in the
report as history; the successful final run does not establish its cause. Bounded
36-vehicle timing adds 1.626 ms on flat roads and 2.602 ms on moving/sloped scenes;
CPU submission increases about 0.12–0.28 ms, including driver calls. These are not whole-game FPS claims.
See the [current guide](SHADOWS.md), [implementation and measurements](SHADOW-FEATHER-20261103.md)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-505856a3e350). Earlier two-pixel,
opacity-250 candidates remain preserved as development history.

## Active baseline — 2026-11-02

The user selected this native Linux port as the sole development baseline and
retired further work on the former Wine/DLL mod. Preserve the old installation,
experiments and supplied media as read-only provenance. Do not resume wrapper
or DLL development as part of native work. Original assets now have their own
verified 39-file copy in `local/oem-v1.19.2-game-data/`; the normal local asset
view no longer points into the retired mod. The existing G-Police Recomp shortcut
continues to use `build/gpolice-native`, `build/GPoliceNative.ini` and the native
campaign saves. No old-mod files were changed or removed.

Start with [NATIVE-BASELINE.md](NATIVE-BASELINE.md) for current feature status and
[STAGE-STATUS.md](STAGE-STATUS.md) for acceptance scope. The entries below retain
their original dates, hashes and test counts; later entries supersede historical
plans. Stage 3 sign-off is a dated milestone, not evidence that subsequently
reported renderer defects were already fixed. Full campaign progression remains
user testing; Windows implementation/testing and installers remain deferred.

## Historical development record begun 2026-11-01

## N001: preserved input, isolated repository, actual tools

Selected original OEM v1.19.2, not the modified normal installation. PE32 i386,
Watcom-style AUTO/DGROUP sections, entry VA 0x4beb4c, base 0x400000, image size
0x445000. Ghidra 12.1.4 via REA reports 1956 procedures and 1449 defined strings;
this is discovered coverage, not a complete code census. Entry pseudocode has
implicit ECX register inputs and stack tracking warnings. Retain machine-state
lifting rather than treating pseudocode signatures as trustworthy C interfaces.

Host: Ubuntu 26.04.1, x86-64, GNOME Wayland/Xwayland, GCC 15.2, CMake 4.2.3.
Exact tool input and upstream revision are in `evidence/`. SDL headers and Python
modules were downloaded only into this isolated directory; no system install.

Previous restoration ledger C058/C060 documents successful private mission runs;
these are historical reference evidence, not a fresh baseline or native success.
Private launches must retain verified hardware-free audio routing. Native SDL
dummy audio checks may test CPU/API paths but cannot certify audible output.

## Acceptance

Stages 1 and 2 are complete on the tested Linux host. The source-clean build
passed and the repaired native executable completed Mission 1 on the visible
X11/Xwayland desktop through ordinary controls. The user confirmed no crash and
saved the result; a private copy reloads into the Mission 2 briefing. Read-only
state observations independently verify the primary objective chain and mission
accomplishment. See N016–N018, TESTING.md and STAGE-STATUS.md. Earlier numbered
entries retain historical failures and the acceptance boundaries at that time.
Full-campaign, Windows and audiovisual equivalence remain Stage 3 work.

## Initial experiments

- Fresh pcrecomp clone; revision pinned in evidence/pcrecomp-commit.txt.
- PE inventory in evidence/pe-headers-imports.txt and pe-analysis.json.
- Full default translator running; logs and discovered function catalog retained.
- Framework research: pcrecomp preferred; recomp-kit credible secondary candidate.
  PSX G-Police project targets MIPS and disc/BIOS runtime, not this PC binary.
  McSema archived, IDA-dependent; uwin experimental; retrowin32 emulator, not AOT.
- Known unvalidated risks: x87 uses double registers; original Direct3D execute
  interfaces differ from runtime D3D3; Watcom register ABI, indirect dispatch and
  function boundaries require actual runtime and differential tests.

## N002: full translation and native Linux link

Pinned pcrecomp revision: ef3f0da6e08a8eb7a3f869273f3df071ca8d7373.
Default whole-image recovery emitted 8737 candidate functions/entry labels in
175 C translation units, approximately 162 seconds for translation. This is not
8737 confirmed original source functions; candidate recovery includes overlapping
and likely spurious boundaries. Ghidra found 1956 procedures independently.

The generated image links with the Linux win32hle runtime as an x86-64 ELF
(`build/gpolice-native`, Debug approximately 182 MiB). Initial interrupted builds
were resumed; final compilation succeeds. The framework host selftest passes.
This validates the host/compile path, not the game's original behaviour.

41 emitted UNIMPLEMENTED instruction sites now abort explicitly if reached.
Some far calls/IRET/CLI sites are likely misidentified data; original Watcom int 6
paths may be meaningful. Do not delete them or silently return success. The
strictification script is idempotent and preserves the inventory. Validate actual
reachable unsupported addresses against disassembly before rewriting.

Preparation hash-gates the unmodified OEM executable. Watcom sections have zero
VirtualSize but nonzero raw data. Upstream PE loader uses min(raw, virtual) and
would discard them; the separate preparer retains the complete raw sections.
`GPNAT001` stores image state and named import records. It contains original
instruction bytes mixed with constants/tables, retained as non-executable data;
this is not a code-free asset extraction. The host executes generated C dispatch,
not these bytes, and does not need Wine, Proton or the original EXE file at runtime. The snapshot and generated C are proprietary local outputs; never publish.

Snapshot: 4479812 bytes; SHA256
049b8c33c1d61c6485c13fc02e23ba3dab6572c69f589b80d820efd95d02a845.
Raw snapshot loader validates structural bounds; scripts/run.py additionally
validates the complete expected snapshot hash. Only this OEM build is supported.

## N003: measured CPU correctness limits

`tests/original_cpu_differential.py` lifts bounded, exact original instruction
blocks and compares the C execution with Unicorn x86 under controlled inputs.
59 cases cover member access, integer multiply/carry, render fixed-point math,
volume arithmetic, input comparisons and Watcom x87 routines. Upstream: 56 pass,
3 fail. FNINIT was emitted as a comment and did not reset the control word.
`patches/pcrecomp-fninit.patch` resets the available model state; regenerated tests
pass 58/59. The unresolved original CRT TBYTE multiply at 0x4e575d loses the low
mantissa bit of (1 + 2^-63) at CW 0x037f because the runtime stores double.
Original code at 0x4e570c sets extended precision. This is an actual numerical
mismatch; its effect on gameplay has not yet been measured. Full x87 status,
exceptions, rounding and per-instruction precision remain unaudited.

The oracle is an emulator, not real x87 hardware. Controlled sub-block agreement
does not prove caller ABI, recovery boundaries or a complete function/game.
The test now returns nonzero for mismatches; the one failure is an explicit known
failure, not a passing suite. Raw byte-derived results remain local in
`evidence/cpu*`; `cpu-fninit-summary.txt` records aggregate results.

## N004: original startup executing through host replacements

The host maps C: to a private save directory and D: to existing game assets, with
read-through asset/write-to-save overlay. It seeds the original registry paths.
Manual code is separate in src/; no original executable instructions were patched.
The startup dialog hook posts the actual Play-button command (control 102) only
under GP_AUTOPLAY. It does not assign game success flags.

Implemented and exercised by original startup:
- Win95 version identity, avoiding unimplemented NT-only CRT branches.
- UTF-16 command-line string still requested by the CRT.
- Fixed-count Windows-1252 CharUpperBuffA, including embedded NUL bytes.
- Process-local screensaver query/set, without changing the desktop.
- Registry value enumeration with name/data buffer bounds and real stored values.
  `registry-test` checks values, short buffers, size query, exhaustion and errors.
- Local CD-audio MCI adapter and volume control using existing extracted WAV
  aliases. It supports the observed MSF/TMSF status, ranges, playback/pause/stop
  and notifications. Exact source-disc INDEX01 positions are needed by the
  original disc validator; WAV lengths alone differ at a one-frame gap.

The ten aliases are MENU, NUMISUC, NUFAIL, SPACE, M1PAT, FIGHT, M1COM, WARPAT,
STEALTH and STELTH2 (.DA WAV files). The read-only OEM CUE TOC is recorded in
`evidence/disc-toc.json`. Native run 010 onwards passes the original CD validation
without skipping its code. Runtime audio fidelity, notifications and complete
cross-track operation remain unverified; SDL dummy is only an API-path test.

Failures and fixes in retained native-run logs:
001 import diagnostic string lifetime; 002 missing GetModuleFileNameW; 003 missing
GetCommandLineW; 004 missing CharUpperBuffA; 005 missing pump hook caused premature
startup return; 006 missing mciSendCommandA; 007 wrong MCI type flag; 008 missing
MSF handling; 009 incorrect disc TOC; 010 missing SystemParametersInfoA; 011 missing
RegEnumValueA. Runs 007/008 retry-loop logs are compressed. MessageBoxA now stops
with an explicit fatal diagnostic instead of automatically retrying a prompt.

Run 012 (exit SIGABRT, -6) gets through registry config, window class creation,
DirectDrawCreate and IDirectDraw2 cooperative-level setup. It then stops at missing
DirectInputCreateA, called through original thunk 0x4f7c32 from 0x4829c3.
That is the current furthest startup checkpoint. Remaining imports at load include
joySetCapture/joyReleaseCapture and unvisited Unicode CRT calls. Do not implement
missing functions as success-return stubs.

Original startup control logic constructs resource 101. A private Xvfb/X11 test
successfully opens SDL's software renderer, but the captured window is black;
this is NOT a displayed startup dialog or original graphical menu pass. Inspect
HLE dialog/GDI painting and presentation, then repeat capture. No native Wayland
or user-session visual test has passed. No native mission has loaded.

## N005: fresh existing-restoration baseline

A fully separate copied Wine prefix runs C058/bundle035, with the known preserved
OEM-derived restoration, original assets and existing mod menus/graphics. This is
a baseline of the user's current installation, NOT the pristine OEM binary and
NOT the native executable. All inputs route to the exact private prefix/display.

The completed retry reached main menu, briefing/loadout, Mission 1 at 3200x2000,
changed player position and angles under mouse/W input, paused and resumed,
returned to the main menu and exited with launcher status 0. The retained flight
capture visibly renders the environment/HUD. A dedicated hardware-free PipeWire
server with WirePlumber policy had only silent-test; captured PCM has 98304 samples,
97762 nonzero, peak 8050. This proves produced samples, not subjective fidelity.
Owned game and private audio socket are gone after cleanup. Normal EXE, GPMOD,
ddraw, INI, CFG and renderer-config hashes are unchanged. Details are in
`evidence/baseline-summary.json` and `normal-preservation-result.json`; raw images,
PCM, process route and observer records stay private under evidence/baseline-retry.
Earlier baseline attempts were interrupted/incomplete and are not acceptance.
No full mission-objective or campaign completion test was performed.

## N006: alternative frameworks and portability

recomp-kit was fetched at 487b94ac17bc10c4796dc4bce8d16ddbdeb7ec1d. Strict whole-image
translation from entry alone rejects 289 literal targets absent from entrypoints.
A second attempt seeded 1812 nonexternal Ghidra procedures; its retained log has
many unadopted-entry warnings and no confirmed complete build (interrupted).
Five original small integer/x87 leaves translate with no reported unmodelled
instructions, but were not execution-differential-tested. Its runtime contains
an interpreter fallback and success-like missing-import defaults that must be
removed/disabled before it qualifies for this task's strict native path. It also
uses double for x87 storage. It is a credible recovery comparison, not an accepted
replacement. Alternative native-test wrapper also encountered missing Ninja;
no passing alternative full runtime test is claimed.

PSX G-Police recompilation targets MIPS/PS1 BIOS/disc behaviour and SLUS-00544,
not this PE32/Watcom PC engine. Use its findings only when a shared asset or game
algorithm is independently demonstrated. A source generator existing does not
establish their full gameplay acceptance. McSema is archived and IDA-dependent;
uwin is experimental; retrowin32 is an emulator; ReXGlue targets Xbox 360 PowerPC;
LLBT's published ARM work is not a drop-in PE32/DirectX host.

Primary references used:
- https://github.com/sp00nznet/pcrecomp
- https://github.com/veritr1x/recomp-kit
- https://github.com/alexbeavs-ps1-ports/g-police-recomp
- https://github.com/NationalSecurityAgency/ghidra
- https://github.com/lifting-bits/mcsema

Current host/build relies on Linux/POSIX, pthreads, Linux SDL shared-object names,
and an x86-64 local SDK include path. These are actual current build limitations,
not a completed cross-platform layer. Separate Windows CMake/library discovery,
address-space allocation and filesystem implementation will be needed. Core guest
state uses fixed-width types and SDL is a suitable shared host boundary. Do not
assume C long double has the same precision on Windows; test or provide a portable
extended-precision implementation. See LANGUAGE.md for the Rust recommendation.

## Historical resume plan at N006 (superseded by README, TESTING and N011)

1. Start with README, this ledger, native-run-012.log and LANGUAGE.md. Rebuild with
   both local pcrecomp patches, and retain the known failing x87 case.
2. Inspect original input setup 0x4829c3 and polling 0x4837f4. Implement the exact
   DirectInput version/device vtables, data format and cooperative/acquire/state
   semantics using SDL events; verify original keyboard/mouse paths and failures.
3. Repair native startup-dialog painting and verify a real image/navigation path.
4. Trace the original 8-bit software renderer as the shortest likely initial path.
   The original hardware path queries IDirect3D v1; upstream supplies D3D3, not
   v1 execute-buffer compatibility. Do not alias different interface vtables.
5. Continue explicit missing-function/control-flow recovery, resource loading and
   full original menu/mission tests. Expand x87 tests around reached paths, compare
   with real i386 hardware where feasible, then fix extended precision/rounding.
6. Validate Mission 1 movement, collision, objectives, effects/music, pause/resume,
   teardown/reload, and real Wayland/X11 delivery before claiming Stage 2 complete.
7. Only after that gate: Stage 3 should package install-time input verification,
   consolidate platform services, add Windows builds, reproducible release builds,
   regression recordings and campaign coverage, then selectively rewrite readable
   modules. Rust is optional at small stable interfaces; no engine-wide rewrite
   is justified by current evidence.

No native gameplay acceptance, Windows binary, installer or published repository
exists. The runnable ELF is an incomplete startup/debug prototype.

## N007: resumed work — input, original dialog, resource paths and initial state

The user clarified that the Rust question did not pause development. Work resumed
without resetting the prior evidence. Original startup options now visibly render
on private Xvfb/X11 using resource101. `native-dialog-v2.json/png` records exact
corrected-snapshot identity and an actual pointer click on Exit/control103 causing
the original WM_COMMAND handler to exit0. `DIALOG-PAINTING.md` explains the narrow
classic-control painter and DC-origin correction. This is startup options, not
the in-game frontend. Fonts are host substitutes, not pixel-identical Win95.

src/dinput.c now supplies DirectInputCreateA(version0x500), system mouse/keyboard
COM objects, standard formats, state and buffered events. Real original setup
calls SetDataFormat/SetCooperativeLevel/SetProperty/Acquire for both devices.
Synthetic events verify relative movement consumption, extended scan codes,
buffer peeking/consumption/overflow and unacquired failure. Controller/force
feedback and arbitrary custom formats are not implemented. Further input review
and live gameplay validation remain in progress.

The first crash after input setup revealed `res.RDR` could not be found because
the process cwd and C: pointed at saves. The corrected host cwd and C: point at
original game data; the read-through overlay supplies private replacements and
redirects writes to saves. D: also maps original data. Actual CreateFile/ReadFile/
WriteFile tests cover relative case-insensitive resources plus relative and C:
configuration writes; original fixture files remain unchanged. Main restoration
and source data are never intentionally written.

More significantly, the first preparer was wrong for Watcom BSS. This image's
uninitialised section has RVA0x12c000, raw-size0x2d7600, raw-pointer0, VirtualSize0,
and IMAGE_SCN_CNT_UNINITIALIZED_DATA. pefile.get_data returned bytes from the EXE
header, which were copied into zero-initialised globals. A bad surface pointer
0x531e68b3 at guest0x587fdc exposed this. Preparation now skips uninitialised
sections and bounds-checks every file-backed section. `tests/prepared_state.py`
independently checks every known file-backed range plus all BSS bytes zero. The
old snapshot remains local but is rejected by the runner; direct loading also
rejects nonzero BSS in the next rebuilt binary.

Corrected state: local/original-v2.gpn, 4479812bytes, SHA256
26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64.
All earlier run evidence used the invalid initial state and establishes only the
specific exercised API/CPU observations, not whole-image correctness. A new
corrected-state private startup/Exit pass is recorded separately.

Corrected state progresses through resource files RES.RDR/RES.RDA/RES.RDT and
DISK1.RDT/DISK2.RDT, initializes original 640x480x8 software rendering, palettes,
flip/backbuffer and keyboard buffering. It then crashes at0x484fe8 in Watcom
strstr, called by keyboard configuration parsing. Original assembly uses
intentionally overlapping instruction streams; generated blocks incorrectly
fall through into a second overlapping body, including an extra POP ES. This is
a lifter control-flow error, not resource corruption or a reason to rewrite
keyboard configuration. Generic fallthrough repair/regression work is ongoing.

Extended x87 patches now pass272/272 exact OEM block cases and804/804 synthetic
arithmetic/conversion cases at O0 and O2, plus374/374 upstream cases in both modes.
`evidence/x87-verification.json` retains scope and platform limits: GCC15.2 x86-64,
masked basic arithmetic/conversions/precision/rounding; full exceptions/status/
tags/transcendentals remain incomplete. Unsupported control words abort.
Strict dispatch now aborts missing ICALL/ITAIL targets instead of returning0;
the valid return-address sentinel remains supported. The whole-game extended
build requires regenerated C and consistent definitions; integration ongoing.

## N008: integrated CPU fixes, original movie decoder and generated code

The overlap repair is complete: old whole-function `strstr` translation crashes,
while the repaired generator passes54/54 controlled cases at bothO0/O2 against
Unicorn, all modeled registers/flags/writes and Python substring results. Added
explicit actual-successor jumps preserve both original overlapping streams.
All six recorded framework patches apply to a pristine pinned checkout and
exactly reproduce the eight changed files (`patch-integration.json`).

Full generation took144.5s; all8737 candidates compile with extended x87 and
strict indirect dispatch. The eight host tests pass. Native binary SHA256
136aab335c90497ff3502b1877df50aa7082f26d18f1f2e0362c6161220f86f9
passes the earlier keyboard configuration crash and initializes DirectSound and
the original intro's640x480x32 surface, opensINTA.MPG and starts decoding it.
Run `startup-20261101-123947` uses local/data-view, which contains39 linked
asset files and noEXE/DLL/installer. `scripts/asset_view.py` builds a new view
without replacing existing directories; writes still require a separate overlay.

Strict dispatch now exposes a real runtime-generated-code dependency. Original
0x4f1c1a calls an entry selected from the table at0x52b018. The target is in a
heap allocation (0x121bcb51 in GDB runs), holding actual generated32-bit x86.
Its observed body combines four-dword table lookups and writes a block; it is
not a corrupt raw-file pointer. The guest bytes remain nonexecutable. Captured
local/movie-heap.bin and movie-stack.bin plus evidence/movie-state-gdb.log retain
an exact state for a native algorithm replacement and differential tests.
Investigating its generation/parameterization is the next runtime task. Do not
silently return from the missing target or execute the heap's original code.

Input review is complete at the adapter level (INPUT-ADAPTER.md): held state,
focus reacquisition, guest-clock timestamps, enumeration and both original
foreground/nonexclusive hidden-cursor capture and exclusive capture pass dummy
and ownedX11 tests. Actual native flight remains untested. Audio review is in
progress; known play-range/time-format, pause/volume and notification defects
are being repaired, so current audio does not yet establish correct playback.

Current resume order supersedes N006's older checklist: finish generated movie
kernel recovery, continue original frontend/mission startup, integrate/retest
music fixes, then run visible private menu/flight and isolated real-audio checks.
Stage2 remains incomplete and normal restoration files remain unchanged.

## N009: native movie transforms, CD semantics and DirectSound notifications

The movie-generated-code dependency is now a finite native C algorithm, with
strict recognition of the original generator's256 known output templates. Its
39,519 generatedbytes stay nonexecutable data. The algorithm sums four wrapping
32-bit lookup values for selected coefficient rows; context-dependent addresses
are explicit parameters. All256masks×8columns×4inputpatterns (8,192cases) match
Unicorn's original generatedcode on all integer registers, defined flags/DF and
the complete capturedheap. A separate2,048case synthetic suite passes. See
MOVIE-KERNELS.md and movie-kernel-differential.json. Verified binding is inserted
after originalcall0x4d881c, and unbinding after0x4abe27 precedes arena cleanup.
The postprocessor guards exact original callsites and keeps the generated-code
macro ahead of the movie header. Unknown/changed entries remain strict misses.

The CD adapter now respects MSF/TMSF play ranges, media-end defaults, disc/track
status, cross-track timing, paused volume changes and cancellation/completion
notifications. Direct sourceBIN reads proved all nine pregaps are silent (eight
150frames; one149frames). Synthetic PCM tests plus real SDLdummy queued playback
pass atO2 and with adapter-scoped ASan/UBSan. MUSIC-ADAPTER.md records the remaining
loudness/fidelity/command-subset limits. This is not native-mission audio proof.

Actual privateX11 Escape input exercises the original intro-skip branch and
reaches main sound initialization. It exposed an invalid upstream COM alias:
QueryInterface returned IDirectSoundBuffer for IID_IDirectSoundNotify, so the
original SetNotificationPositions call reached GetCaps with guestaddress2.
The distinct notification interface now shares buffer lifetime, retains event
objects, signals real mixer position/loop/stop transitions, and rejects unknown
IIDs. Public COM/mixer and SDLdummy tests pass, including duplicate isolation,
registration rollback, release-order lifetimes and handle close/reuse.

Host event references retain event objects independently of reusable handles.
Audio threads only atomically signal the retainedobject; they never access the
handle table or take the guest machine lock. The event test passes2,000threaded
transitions, auto/manual reset, closure and handle reuse. This closes a concrete
lifetime/race introduced by notifications without broadening the whole wait API.

Integrated binary236f0bcf... passes12hosttests. Native no-skip startup binds the
movie kernels and decodes originalINTA.MPG before stalling in an original timer
poll loop. The intro-skip private run visibly renders originalTITLE.BMP at640x480
scaled2x, initializes the original streamingbuffer/notificationthread, then
stalls. Screenshotlocal/menu-probe-notify-fixed/frame-10.png was reviewed. This
is title artwork, not the in-game menu or playablemission.

GDB identifies advanced-lifter scheduling omission: original soundworker
0x4a8e94 spins4a8ead→4a8f7e→4a8f85 while holding the guest machine; main is blocked
in hle_yield waiting for it. Original movie polling in0x4db6e0 similarly prevents
timer callbacks from running. No generatedadvanced C containsRECOMP_BACKEDGE,
although the runtime and old generator implement that protocol. General loop
scheduling plus full sharedCPUstate preservation is the active repair. Probe
logs underlocal/menu-probe-hang-gdb andmovie-probe-hang-gdb preserve allthreads.
An X11 focus race producedBadWindow during one probe; the harness now records
Xerrors, retries stalefocus handles and cleans up the ownedprocessgroup. Host
process inspection confirmed no nativegame/Xvfb/GDB process left running.

Neither title capture nor component tests completeStage2. Native frontend,
mission, flight/collision/objectives and actual private audio output remain open.

## N010: cooperative scheduling, preserved saves and native menus

The generator now inserts scheduling probes at backward/self branches and
computed transfers. Full modeled CPU context is preserved across guest-thread
handoffs, including lazy flags, exact x87 sidecars, SIMD and segment state.
Four synthetic two-guest-thread configurations pass 32 flag exchanges; removing
the probes reproduces starvation and the earlier context saver fails state
assertions. Both default and extended x87 suites pass 374 cases, and the original
Watcom string-search regression still passes 54 cases. THREAD-YIELD.md records
coverage and limitations. Full regeneration emitted the same 8,737 candidates
in 147.2 seconds, with strict failures retained at 41 unsupported sites.

A separate MCI_WAIT defect held the guest lock during SDL delays. Concurrent
close/replacement now ends the original wait safely using playback generations;
volume changes retain the logical playback. The old concurrent close blocked
for 1,066 ms. Corrected O2 tests return after 87 ms for close and 22 ms for
replacement. These are synthetic dummy-audio tests, not actual music acceptance.

The first real native startup also exposed DeleteFileA bypassing the save layer.
Only a temporary asset-view symlink was removed; all 39 original assets retained
their recorded hashes. Mutations now use private persistent deletion markers,
copy-on-write rename, and guarded private paths. Tests cover deletion/recreation,
plain-file write readback, readonly attributes, truncation, merged enumeration,
rollback, and private symlink/hardlink aliases. Original payload contents, inodes,
modes and modification times remain unchanged in those fixtures. A new
local/data-view-v2 contains 39 fresh asset links; subsequent native menu runs
leave both these links and all original source hashes intact. See
OVERLAY-MUTATIONS.md and native-menu-asset-preservation.json.

The combined build passes all 12 CTests. All checked-in patches replay onto the
pristine pinned upstream tree and match the tested source. Bootstrap now validates
the whole stack, recognizes known intermediate states, and refuses unknown edits
or a non-pinned existing checkout before changing it. The scheduling patch is
last because it depends on the extended CPU-state and manual-dispatch patches.

Native binary e36de625... now renders the original main menu. Escape opens the
quit prompt, and Return on No returns to the main menu (reviewed screenshot
local/menu-probe-keyboard/frame-3.png). The former repeated intro-skip Escape
inputs now reach the menu quickly enough to open that prompt; it is a test
sequence effect, not a runtime failure. Absolute mouse warps are not valid
menu placement while the original relative-input cursor is active. Original
0x42ca08 adds DI deltas directly to 0x5052ec/0x5052f0; relative-motion testing is
being added without changing that behavior.

Binary 29fe540b... includes final save-cache invalidation and clearer music
diagnostics. New Mission opens CAM1A.MPG; reviewed frames at 4 and 10 seconds
show the original logo transition and a later animated campaign scene. Escape
skips that movie into Mission 1's briefing. The reviewed 6-second capture is
local/briefing-probe/frame-6.png. These are actual original menu actions through
XTest on an owned Xvfb display, not internal game-state overrides. Mission launch
is the next test. All these probes use SDL dummy audio; music's second device
open currently returns MCI error 257 and requires a real isolated audio run.

Continuing from the briefing exposes the next real renderer limitation. Original
sub_004C862A writes a palette pointer into four instruction displacements,
including 0x4c8896. The generated C retains the initial 0x12345 placeholder;
its load at original 0x4c8894 segfaults. This is self-patched operand data, distinct
from the movie's generated instruction templates. GDB captured exact first-entry
registers and all three readable guest-memory ranges (63 MiB) under
local/renderer-entry for differential validation. Native-data reads for verified
patched operands are under development. No mission load or gameplay pass exists.

The same binary subsequently passed actual private native audio capture on a
dedicated hardware-free PipeWire server with WirePlumber policy and an explicit
Pulse socket. Only silent-test and its monitor were present. Native DirectSound
opened pulseaudio at 44.1 kHz, CD track 2 queued 10,929,744 bytes, and New Mission
played CAM1A.MPG. The 12.38-second stereo capture contains 771,552 nonzero samples
with peak 16,816; all owned audio groups and the private runtime were removed.
This verifies signal output along the menu/movie path, not subjective fidelity,
event synchronization or mission audio. The earlier music-open error does not
occur on this real isolated backend. `native-menu-movie-audio.json` records the
result; PRIVATE-AUDIO.md describes the helper and its failure/cleanup tests.

Private run local/native-menu-exit selected Yes using Right then Return and
exited naturally with status 0 after 2.68 seconds, before harness cleanup. It
used real isolated audio; all owned audio groups were removed. Its generated
configuration confirms the original keyboard bindings, recorded in
PROTOTYPE-CONTROLS.md. A separate native relative-mouse run measured exact
(20,-10) cursor movement and dismissed the quit prompt with a button event.
No cursor-scaling runtime change was needed. NATIVE-OBSERVATION.md records
read-only diagnostic fields and the correction from invalid float orientation
interpretation to verified 16-bit angle words.

## N011: native renderer operands and first Mission 1 flight

The renderer's mutable instruction operands now remain guest data read by the
generated C. A verified catalog covers 219 direct stores, 125 store targets and
116 affected instruction sites, appearing in 605 generated copies across six
files. Seven embedded data targets retain normal data reads. Finite ModR/M and
conditional-branch variants have explicit native cases and reject unknown forms;
no guest instruction stream is executed. The integration is reproducible from
scripts/lift.sh. See RENDERER-OPERANDS.md for byte checks and coverage limits.

All 464 isolated cases pass at O0 and O2. The original captured renderer routine
matches registers, defined flags and all 98 changed memory bytes; the unpatched
negative control produces 23 wrong pixels. Inventory, pristine integration,
idempotency and refusal checks pass. The combined native build passes 12 CTests.

Binary f5011966ecdc32a9d59a899daa89dba9c0af182bd067d6ac7bff2a4d76a5c51f
loads Mission 1, plays its scene transition and renders the city, other aircraft,
cockpit and HUD. The 55-second real-input run changes heading in both directions,
pitch down/up, hover altitude and forward position. It renders the original pause
menu and resumes. Building contact produces visible damage feedback; this is
bounded collision evidence, not complete physics equivalence. Fire and scan
events were delivered, but projectile/target completion requires further proof.

A separate run records pause flag 1 and exactly identical cached position at
26 and 28 seconds. Resume clears the flag. The mission quit prompt uses vertical
Yes/No choices; Up and Return release the player and return to the campaign menu.
Selecting Continue then starts CAM1A.MPG again without a crash. All three mission
probes remained running until their bounded harness cleanup; the final logged
ExitProcess is not evidence of a natural user exit. Original menu exit remains
separately verified in N010.

Actual mission-path stereo PCM was captured through the private silent sink;
the 55-second control run has 4,381,872 nonzero samples and peak 28,167. This
establishes signal production across gameplay and pause/resume, with subjective
fidelity and individual effect attribution still open. Owned services were
removed. All 39 source assets and their new view symlinks remain intact.
evidence/native-mission-initial.json records observations and reviewed frame
hashes; tests/scenarios contains the real-input control and pause/quit sequences.

Native Wayland startup, intro, main menu and campaign movie also pass in a
private headless Gamescope compositor, including native Wayland keyboard input
and isolated stereo audio. NATIVE-WAYLAND.md records backend-specific results,
exact hashes and cleanup. A misleading cached image preview initially suggested
a logo-only startup defect; byte-identical saved captures show the complete
dialog, so no runtime painting change was needed. A subsequent 42-second native
Wayland run loads Mission 1 and verifies heading, pitch and hover changes plus
visible pause/resume. It captures 3,150,357 nonzero PCM samples, peak 26,000, with
all owned processes cleaned. Visible GNOME and complete Wayland mission
acceptance remain distinct from this private test.

Stage 2 remains open for cargo/objective progress, fuller combat/collision
coverage, repeat mission loading and save/reload. STAGE3-PLAN.md describes later
engineering work without treating this partial milestone as completion.

## N012: configuration persistence and manual progression handover

The original Sound Setup OK path saves SFX volume5 to4, exits naturally with
status0 and reloads the identical configuration in a fresh private launch. The
reload UI visibly retains four SFX bars with music at5. Pause-only volume changes
do not persist. The original settings save also normalizes four software graphics
flags from ON to OFF in private saves; this remains an observed unresolved detail,
not a host rewrite. CONFIG-PERSISTENCE.md records the complete diff and tests.
All39 original assets and view links remain unchanged.

The user elected to test progression manually. The adaptive private flight run
was stopped and cleaned after147.67seconds with health100, no completed objective
and no tunnel crossing. Its final observations are diagnostic evidence, not a
saved position. MISSION1-ACCEPTANCE.md records the original mission trigger chain,
scan semantics and gates; heading0 moves toward increasingZ, heading90 toward
increasingX. The first hostile encounter precedes the cargo-route opening.

The user-started scripts/play_native.py validates the supported prepared state,
checks required assets, rejects nested asset/save directories and retains private
saves/logs. Its check-only path creates no saves. An owned private X11 launch
displayed the intro and captured245817nonzero PCM samples; interrupt cleanup
removed the child/audio services. This is launcher-path proof, not visible desktop
acceptance. TESTING.md is the current manual test and handover entry point.

## N013: visible Wayland mouse failure

The user reports the visible native Wayland startup window accepts no mouse
clicks. This supersedes any implication of complete desktop-input acceptance.
That process subsequently exited0. The same native build was relaunched with
X11/Xwayland for manual comparison; private X11 startup clicking previously
passed. No Wayland root cause or repaired desktop mouse path is claimed.

## N014 — saved mod flight controls and startup cursor (2026-11-01)

The user requested continued development with their existing restoration's
controls for the next play test. Read the actual installed CFG and INI; preserved
both byte-for-byte. The separate native launcher now imports only keyboard
bindings and mouse/strafe preferences, once per private overlay, preserving
other settings and later Control Setup edits. Exact profile/hashes and rollback
are in MOD-CONTROLS.md. Original mod free-camera/HUD/FOV tools are separate and
remain deferred.

Native adaptation reuses C026/C053/C054 mouse displacement, gates and wheel
policy, and C055 lateral thrust/visual lean. It observes the single original
mouse poll, preserves keyboard precedence, uses the original physics setter and
post-contact velocity, and keeps native simulation/aim matrices separate from
render copies. KEY_NONE has a guarded keyboard-only codec; the original fallback
would reset the complete CFG. Integration checks the original EXE identity and
all 127 copies at 19 native integration sites; fresh lifts run the same script.

Seventeen CTests, four import/integration Python tests, nine Wayland input
confinement cases, 3,744 original speed-block comparisons and adapter math/ABI
sanitizer checks pass. Original state is observed read-only during GUI tests.
Private X11 flights verify hover/thrust/turn actions, Q/E movement, left Fire,
right Scan, wheel pulses, view change, +/-360-degree raw mouse displacement,
+/-16000 pitch limits and immediate reversal, pause suppression and held-Q
rearming. Real stereo output is retained from the hardware-free sink. X11 v2's
attempted Quit sequence resumed flight; it is not a new normal-exit pass.

Private native Wayland first missed the movie-skip timing and reached loadout,
so that run is explicitly not flight evidence. The corrected route verified
mouse yaw/pitch, Fire/Scan, Q/E, pause/resume and resumed mouse input. It exposed
pause-arrow inversion. An initial action-mask adjustment (binary 74777522...)
passed its unit check but failed the real menu test: Down still moved upward.
That candidate is superseded. OEM pause-list code at 0x465ed3/0x465f26 and
0x465f82/0x465fba queries the saved pitch scan codes directly through 0x48373c,
independent of the action mask. Four guarded call-site hooks now supply physical
Up/Down only while paused on the imported keyboard profile. The original
key-edge/repeat handler and flight layout remain intact. Final private Wayland
runtime evidence confirms Down selects Restart, Up
returns Resume, Down twice reaches Quit, and Return opens its confirmation.
The corrected build SHA-256 is
`0d7e8df5304f009e404b31877a60b6f9a6a994192b4b3488ad226232bef7dadf`.
All 17 CTests and the four import/integration cases pass.
The original pre-controls checkpoint is retained in checkpoint-n013.json.

The startup had hidden the SDL arrow regardless of the original ShowCursor
state. Main now supplies hle_cursor_shown as the screen cursor hook. Actual
Wayland pointer clicks reach original Play/Exit; protocol shows a real cursor
surface at startup and hides it when the game draws its own cursor. The
Gamescope capture omits native cursor pixels. No speculative HiDPI warp change
was made: this OEM path does not import SetCursorPos/GetCursorPos. Visible GNOME
at200% remains a user acceptance check.

All39 original asset hashes/view symlinks and the original installed mod CFG/INI
remain unchanged. Tests use private displays/audio and clean owned processes.
Stage2 remains incomplete: mission objectives/completion and full acceptance
are still pending. STAGE-STATUS.md answers the user's requested Stage1/2 work
list and distinguishes Stage3 work from prototype requirements.

The final confirmation pass (`local/modern-controls-wayland-quit`) selects Yes
with Up and returns from Mission 1 to the campaign menu. All 14 imported keys,
including KEY_NONE, remain in the saved CFG. This run captured 3,666,271 nonzero
stereo samples on the verified hardware-free sink; its owned game/compositor
and audio services were cleaned up. It is a mission-quit pass, not mission
completion or a full natural program-exit pass. The existing visible game was
not disturbed; its next launcher run applies the saved profile once.

## N015 — application-menu shortcut (2026-11-01)

Created the user-requested `G-Police Recomp` entry at
`~/.local/share/applications/gpolice-recomp.desktop`. It runs this project's
`scripts/play_native.py --video x11` with system Python, normal audio and the
existing separate native save/profile workflow. Its own icon is copied from the
installed original game icon to
`~/.local/share/icons/hicolor/32x32/apps/gpolice-recomp.png`.

The launcher preflight and desktop-file validation pass. Application and icon
caches were refreshed; GIO resolves the exact name, command and visible menu
entry. The original Wine launcher hash is unchanged. No game was launched for
this shortcut-only request; a GNOME menu click was not automated. Exact paths
and hashes are recorded in `local/application-menu/result.json`.

Rollback: remove only the two newly installed `gpolice-recomp` files above and
refresh the application/icon caches. Native saves, controls and the original
G-Police launcher are independent of this menu registration.


## N016 — enemy-hit crash and retained crash reports (2026-11-01)

The user reported two crashes when firing at an enemy, possibly when a shot hit.
Both original launcher runs, local/play-runs/20261101-152333 and 20261101-152426,
retained SIGABRT (-6) and the same fatal diagnostic:
`ICALL: unresolved VA 0x00417D08 from 0x0047DB90`. Both used N014's 0d7e8df5
build; these logs remain unchanged. The reported enemy is beyond the first
warp gate, consistent with the original Mission 1 event/actor analysis.

The original registration at 0x416656 stores callback 0x417D08. This is a valid
Watcom entry starting push ECX/ESI/EDI/EBP. Heuristic discovery instead retained
a false overlapping candidate at 0x417CF0, beginning in an adjacent jump table;
its decode at 0x417D05 consumes the actual entry byte. The callback was absent
from native dispatch. An audit of literal stored code pointers found six omitted
entries. scripts/integrate_callbacks.py hash-checks the original executable and
all six registration instructions, lifts their exact bodies and required direct
dependencies, checks unresolved calls/tails, and installs sorted declarations
and dispatch entries. It does not skip the callback or supply a success stub.
The fresh-lift pipeline now applies this integration before native hooks.
Dispatch contains 8743 entries; the six new bodies introduce no unsupported
instructions. Guarded, idempotent integration and wrong-image refusal pass.

The launcher now pins the opened native ELF identity, retains unique run folders
and writes early/final status plus crash.txt, run.log and a failure summary.
Fatal-signal handling records signal/host address, best-effort shared guest state
and recent indirect calls without dereferencing guest pointers. It preserves
the fatal signal and uses a main-thread alternate stack. Twelve controlled
cases pass, including stack overflow and two independent retained crashes.
The actual error dialog was rendered and dismissed on an owned private X11
display. See CRASH-REPORTING.md and evidence/crash-reporting.json for limits.

The repaired build SHA-256 is
`c17bff62884e3097636f5a98ca45c68df96099fe8d1698d9b830efe269cb935a`.
All 18 CTests pass. Callback integration, eight observer fixtures, four controls
import/integration cases and nine navigation-helper cases pass. Full enemy-hit
and mission acceptance is being tested separately; these component results do
not establish it. Early firing-at-scenery probes did not reproduce the user's
crash and are not combat acceptance. One private navigation attempt stopped
because a screenshot delayed live input ingestion; that is a probe limitation,
not a native-game crash. Subsequent navigation separates screenshots from the
probe input loop.

The visible X11 session `local/play-runs/20261101-154736-gu_uyu7_` uses the
exact repaired ELF. The user flew to the first enemy and explicitly handed over
the paused session. Read-only observation runs in the launcher's ancestor; input
uses ordinary X11 keyboard/mouse events. Initial keyboard-only-focus attempts
did not deliver useful relative aiming. Placing the pointer inside the paused
client before resuming corrected the test-input setup. No native control change
was needed. Normal cannon Fire was observed in seven consecutive samples; enemy
ID 8 disappeared and gate 3-to-4 opened together between observer seconds
280.6111 and 280.8132. Player health remained 4938 throughout that firing interval.
The process remained alive and crash.txt empty. Subsequent ordinary flight crossed
the newly opened gate into dome 4. This is a successful enemy-hit/kill regression,
not just firing into scenery. See evidence/combat-regression.json and the local
user-handover validation-derived.json for exact identities and sample bounds.

## N017 — complete clean build and Stage 1 closeout

The isolated source-clean experiment in local/clean-build-combat-final replayed
all patches onto the pinned framework, regenerated from empty generated/ and
build/ directories, reproduced every one of the 178 generated files and the
correct startup snapshot, and passed all 18 CTests. All 99 frozen build inputs
and both framework trees remained unchanged. Total elapsed time was 908.958s.
Compile/link settings match after normalizing project paths. The clean ELF hash
differs because this is a Debug build in a different source path; bit-identical
binaries, a hermetic toolchain and a fresh-machine bootstrap are not claimed.
This closes Stage 1's clean-build criterion. BUILD-REPRODUCIBILITY.md and
evidence/clean-build-summary.json retain the procedure and exact evidence.

## N018 — complete Mission 1, saved campaign and Stage 2 closeout

The visible session continued after the successful enemy-hit regression. The
user resumed from the cargo approach, scanned cargo 20 and suspects 3/4/5/6, then
destroyed the armed final suspect. Read-only observations recorded primary
completed mask 0x0→0x1→0x3 and mission accomplishment 1 across 27 samples. Failed
mask stayed 0; the optional Epsilon bit 0x10000 did not complete. The original
ending/menu transition cleared the player pointer. The user explicitly reported
“mission complete, no crash, made a save.” No mission state was assigned by the
observer/input tools. This closes the essential gameplay acceptance, not just
menu or flight acceptance. Detailed brackets and limits are in
local/combat-crash/user-handover-20261101-154735/validation-mission-completion.json.

The new native gpolice.sav is 919 bytes, SHA-256
16461540e005ea853decceee39d377859ea265d09a576929d030669cf0e91333.
An independent process on an owned private X11 display with isolated silent
PipeWire audio loaded a copy through the original Load Mission menu. It showed
Level Completed 1, Objectives Achieved 2/3, enemy kills 6, civilian kills 0, 84% hit
ratio, and opened the Mission 2 briefing after load confirmation. No Mission 2
gameplay claim is made. The original user's save was not altered by this check.
The exploratory v1 reload probe idled into attract mode; only v2 establishes
save loading. The public game was left open without further automated controls.

One nonfatal music resume request near the ending was rejected with error 282. Original
TOC code leaves MSF selected; pause caches that word, reopen selects TMSF, and
resume submits the cached value unchanged. Success and menu tracks still queue.
MUSIC-ADAPTER.md and evidence/music-mission1-transition.json preserve exact
addresses, API contract and a proposed guarded compatibility fix for Stage 3.
No runtime change was made after the accepted build and clean-build experiment.

Stage 1 and Stage 2 are complete for this host and supported OEM release.
README.md, TESTING.md, STAGE-STATUS.md and evidence/checkpoint.json now reflect
the accepted build. The pre-repair checkpoint is retained as checkpoint-n014.json.
Stage 3 retains full-campaign/optional-objective testing, audiovisual parity,
performance, platform portability and persistent debug-checkpoint experiments.

The v2 reload instance subsequently exited through the original menus with code 0
at 216.773s. No X11 errors occurred; all private audio services were cleaned up.
The copied save and original user save retained the same recorded hash. All 99
frozen build inputs still match the accepted clean-build manifest after reporting.


## N019 — native settings, restoration modules and direct graphics development (2026-11-01)

The accepted Stage2 commit17233dc is tagged and its executable/snapshot are
retained under local/stage3/baseline-17233dc. The original restoration repository
and all synced sources remain read-only. Windows implementation is deferred.

The directory INI was reconstructed from the actual current mod settings, not
historical assumed defaults. Strict native parsing and atomic Mouse-editor
updates preserve later edits. The original CFG remains authoritative for saved
keyboard/audio/profile preferences. One-time migration backs up the prior CFG,
retains independent graphics profiles and records source/output hashes.

Native source now implements detached F8camera, pause-aware F9HUD, keypadFOV,
optional keyboard presets, capture policy, original full-detail and bounded world
range, baseline FOV scaling and actual-process memory logging. Private Mission2
runs verify these finite changes and selected rebinding behavior with read-only
observation and normal input. They do not establish mission completion. Mouse
visibleOK/save, fresh-process reload and Cancel are recorded separately from the
remaining Defaults/live-action checks in MOUSE-MENU.md.

The direct renderer uses OpenGL3.3core through SDL2. Its checked resource reader,
original allocator leases, palette decoder, texture lifetime, geometry/lines,
frontend images, original/supplied artwork, angular/bitmap text and movie output
are native source modules. The original movie decoder, frame queue, audio and
mission/game logic remain compiled original code. No DirectDraw/D3D packet
translation or software-world framebuffer upload is used by the new backend.
Unsupported active paths stop explicitly. The normal launcher retains the
playable reference path while coverage is incomplete.

Actual native boots found an inlined original display alias escaping the first
integration and an SDL GL-attribute ordering error. Complete alias guards and a
post-video-init/pre-window hook repaired both. The next boot reached the missing
movie output, now implemented with all16777216 Y/Cb/Cr combinations compared to
the original table builder. Actual changing INTA frames were reviewed on private
Mesa core output. Frontend primitives and shutdown faults remain tracked in
native-render-boot-stage3.json; component passes are not gameplay acceptance.

The integrated build3 passed44CTest checks. Additional original-code/sanitizer
and GL pixel fixtures have their own explicit scope in the feature documents.
The source-clean build procedure now includes restoration asset inputs. Preserve
all earlier clean-build evidence as historical Stage1/2 proof and record the
Stage3 reproduction separately. The latest source, current integration failures
and next acceptance steps are in ENGINE-ARCHITECTURE.md, NATIVE-RENDERER.md,
NATIVE-PRESENTATION.md, NATIVE-MOVIES.md and CAMPAIGN-COMPATIBILITY.md.


## N020 — native menu/input and movie ownership regressions (2026-11-01)

The Mouse editor now has actual OK/save, new-process reload, Cancel, Defaults,
Defaults/Cancel and pointer-activated Defaults evidence. An original100ms menu
activity gate dropped already-consumed motion/button edges; the native editor
uses the captured activity before that gate, only within its session. Its
original-code comparison covers2,800 cases. In Mission2, saved middle-button
Fire produced six observed Fire samples, old left-button Fire produced none,
and keyboardF remained active. The original user save and native INI are intact.

The direct frontend reached49FD04, reconstructed from the original rectangle
arguments with65,536 original-code comparisons and GL pixel checks. The next
failure exposed a font TEX storage-orientation flag: physical32x16 is used as
logical16x32. Native49C778 now honors that original transformation, with67,584
comparisons. Boot9 passes these paths and stops explicitly at49E480. This is
progress through frontend integration, not complete menu or GPU gameplay proof.

A real movie window-close initially dispatched stale input-object addresses as
new sound objects and crashed. Input globals now detach before final Release.
The remaining decoder continued because close did not request its separate
cancellation flag and tore down its supporting services too early. Three guarded
source seams now request original cancellation, preserve a close arriving during
setup, and allow original movie cleanup before engine shutdown. Normal completion
and skip compare identically against pinned original routines; ASan/UBSan pass.

Actual WM_DELETE_WINDOW at about8seconds now exits0 in the reference and native
renderer with no crash/Xerrors or harness termination. Native playback presented
173 frames; its hardware-free silent sink captured472,191 nonzero stereo samples
and owned-service cleanup passed. This does not establish audio synchronization
or natural full-movie completion. See MOVIE-CLOSE.md and the curated evidence.

Build9 passes all46 CTests. The maintained private probe now distinguishes actual
window-close, a process alive at its deadline, forced cleanup and crash reports.
The direct backend remains diagnostic-only, while the normal launcher preserves
the playable reference renderer. The separate Stage3 clean regeneration now passes: all178 generated files and
the prepared snapshot match, the fresh build passes47CTest checks, and source/
framework drift is empty. See evidence/clean-build-stage3.json. Its identities
remain separate from the preserved Stage1/2 acceptance.


## N021 — tinted menu sprite and first visible native frontend (2026-11-01)

Original49E480 now consumes its original coordinates, raw colours and material
state through a checked native adapter. It preserves clipping before resource
access and the keyed-alpha override even when general opacity is disabled.
All256 original flag bytes are covered across16,384 original-code comparisons;
unit/adapter and private GL pixels pass optimized and ASan/UBSan.

Build11 passes48 CTests. A private silent launch reaches actual main-menu and
Mission1 briefing artwork and then explicitly rejects unsupported polygon496530.
An initially suspected font reflection was checked against actual software
reference captures and quantified shared-title silhouettes. It was not confirmed,
and no cosmetic glyph change was made. No complete menu or native gameplay
acceptance is claimed. Original user files
and the normal reference launcher remain unchanged. The preceding reproducible
47-test checkpoint is commit0eb374b; build11 is an incremental build, not a new
clean-regeneration claim.


## N022 — paused model-switch handoff (2026-11-01)

The user explicitly requested a pause and clean handoff. All workers stopped;
owned private processes are gone. No new development/tests/launches after the
pause. Resume only on a subsequent user instruction. Start with
MODEL-SWITCH-HANDOFF.md and evidence/stage3-pause-20261101.json.

Six polygon variants are now integrated:496530/4968AC,497368/49777C and
497BAC/497FD4. Original comparison covers24,576 cases/603,614 vertices;
unit and private0/4sample GL checks pass, including a correction to refresh
per-object projected origin/dimensions/depth bias. Build13 contains that
correction and passes49 CTests; it has not been launched as a game.

A later engine_bridge change applies the same per-draw scene refresh to the
existing flat/textured paths. Its standalone optimized unit passed, but this
change is newer than build13 and requires sanitizer/full-build verification.
The new native_engine_view unit is not yet in CMake.

Auxiliary49EFC8/4A00CC source and original oracle are preserved but unintegrated.
The optimized oracle passes131,072 cases. The sanitized report incorrectly says
passed:true after nonfatal misaligned uint64 loads in the original fixture;
this is NOT sanitizer acceptance. Separate unit/pixel tests are unfinished.
Textured499138/499608/49B5E4/49B5F4 remain research only; independent blending,
depth-write and inherited-state semantics are not implemented. No new material
API or interpolation-policy change was made. Stage3 was estimated40percent,
not a measured acceptance percentage. The previous clean checkpoint remains
0eb374b, separate from this recoverable paused work-in-progress commit.


## N023 — resumed direct-graphics work (2026-11-01)

The user resumed Stage 3 and took ownership of campaign progression testing.
Engineering continues source-backed graphics development and bounded private
launch checks; the campaign matrix records user outcomes separately from static
or short diagnostic evidence.

A per-draw engine-view fixture now checks the current viewport origin,
dimensions and depth bias. Build14 passed50 CTests and its private direct-GL
launch advanced past the polygon variants, stopping explicitly at textured
callback499138. No native GPU gameplay completion follows from that launch.

Auxiliary UI49EFC8/4A00CC passed131,072 exact original-function comparisons,
optimized/sanitized unit checks and private0×/4× GL pixel checks. The original
oracle's unaligned x86 packed loads are normalized only in its private
comparison source; the runtime remains untouched. Both entries were integrated
with exact stack cleanup. A direct49C2D4 quad passed4,096 original-function
cases, an owned-cache adapter test and private pixels; it was also integrated.
The hash-guarded source integrator is idempotent after these three hooks.
Build17 passed52 CTests. A build16 diagnostic launch (before the quad hook)
again stopped at499138, with no new crash or X error; it is not a mission test.

The direct renderer now has an explicit per-draw material API for blend mode,
depth test/write and cutout. Synthetic GL checks passed optimized and ASan/
UBSan at0×/4×; exact2× was rejected by the private Mesa driver. The four
textured variants have a geometry-only decoder compared against8,192 original
cases/146,216 vertices. They remain unhooked because their blend, colour-key,
stipple and depth state may be inherited. Original-source tracing corrected an
older claim: TEX0x800 selects stippled-alpha state33 in these callbacks; it
does not select depth write. A prototype logical state tracker begins with
unknown texture binding and depth-write state. The state trace identifies22
already hooked bodies that skip original cache writes, which must be modeled
before inherited textured draws are safe. See NATIVE-MATERIAL-STATE-TRACE.md,
NATIVE-MATERIAL-TRACKER.md and NATIVE-TEXTURED-VARIANTS.md.

## N024 — material handoff and scaled-quad correction (2026-11-01)

The diagnostic native backend still hooks35 of45 guarded primitive entries.
Build20 passes59 CTests, and the guarded source integrator reports zero files
to update. A private build19 launch with copied saves and dummy audio reached
the same explicit unsupported `499138` stop after the new `49C2D4` hook; it
reported no X11 errors. This is a startup boundary check, not gameplay or
campaign acceptance. The normal launcher still selects the Stage2 reference
renderer.

An original-code state trace found22 already hooked bodies that write shared
`57963C/579640` material caches in their OEM paths. Isolated transition
helpers now reproduce sixteen of those bodies, including six lines, eight
flat-face variants, the `49E9F0` sprite and `49FD04` rectangle. The separate
UI decoder covers `49C2D4/49C778/49E480`. Original differential oracles
also verify material packets for the four unhooked textured variants and the
two unhooked scaled quads. A mixed three-draw oracle passed512 original
line → UI → textured sequences (3,072 ordered events); deliberately omitting
the UI cache handoff changed every next-draw result. These event decoders are
compiled into the native renderer library but are not wired to live hooks.

The `49D0B4/49DA44` bottom-clipping operands were rechecked against each
function's stack frame. They read the caller's source-height argument, not an
uninitialized local. The original formula uses current source width in the
bottom crop. Both geometry decoders now match4,096 original cases each,
including1,786 bottom-clipped cases, and private0×/4× GL pixels. Their
material decoder matches8,192 original cases; neither callback is hooked.

The fail-closed material translator recognizes proven blend factors and depth
toggles only after every required original field is known. `499138` itself
does not set state14 depth writes, and the initial setup and earlier native
hooks cannot yet establish the inherited value. Its texture device token is
not the stable resource owner. Preserve the diagnostic stop until a session
owner tracks all prior material transitions, resolves the texture identity,
and establishes historical depth/stipple pixel behavior. See
NATIVE-MATERIAL-RESOLVE.md, NATIVE-MATERIAL-SEQUENCE.md and
NATIVE-TEXTURED-OWNERS.md.

## N025 — material initialization and texture identity (2026-11-01)

Build23 passes63 CTests and the guarded source integrator still reports zero
files to update. The executable hash remains
`b6ce935f9398400751f38f2652aae660b3a0c7c84d96614976c9f9eae0ee5ecb`:
the new source is compiled into the library but has no live game-path caller.
The normal launcher remains on the playable Stage2 reference renderer. No new
campaign or diagnostic boot was performed for this checkpoint.

Source-pinned original-code comparisons now cover the complete `4A09D0`
initial material packet (8,192 cases, 147,456 ordered events), `494A18`
scene-material transitions (16,384 cases, 24,028 ordered events), and the
72-byte `4A1CB4` texture registration record (8,192 cases). Both optimized
and ASan/UBSan versions pass. The scene function is already a native session
hook, but its current replacement only copies selected logical fields;
original cache and command effects are omitted. The registration hook caches
native texture resources but does not yet construct the original record or
state-slot identity. These decoders have unit tests and are included in the
build; none is wired into the live hooks.

The logical state tracker now has isolated reached-path models for21 of22
cache-writing primitive hooks and the cached path of the remaining `4A6900`
image hook. The additional auxiliary and UI comparisons pass4,096 and24,576
original cases respectively. The initial `4A6900` comparison covered640
draw/no-draw cases but stubbed an original helper; N026 corrects that scope.
The mixed line → UI → textured comparison still passes512
sequences and detects stale cache in all512 omitted-UI scenarios. The image
hook's uncached creation path, live event owner, and source-backed session
baseline remain unfinished.

The original `494068` initialization is also a native session hook. It skips
capability-selected mode globals `5429B8..5429CC`; the original `4A09D0`
packet is not executed in the direct session. Applying `494A18` cache bits
alone would let later callbacks suppress state commands that no native owner
applied, so the new decoder remains isolated. A contemporaneous DirectX5
reference says depth writes default enabled, but the exact OEM device path and
later indirect writes have not been established. `499138` remains an explicit
diagnostic stop. See NATIVE-MATERIAL-INITIAL.md, NATIVE-MATERIAL-SCENE.md,
NATIVE-TEXTURE-REGISTRATION.md, NATIVE-DEPTH-OWNER.md and
NATIVE-MATERIAL-TRACKER.md. Evidence is in
`evidence/stage3-native-material-checkpoint-2.json`.

## N026 — mode selection, upload-slot link, image-state correction (2026-11-01)

Build26 passes65 CTests; optimized and ASan/UBSan original-code oracles pass.
The guarded integrator remains idempotent and the executable hash remains the
same as N025, so no live game path changed. The normal launcher is still the
Stage2 reference renderer. No campaign or private game launch was performed.

The pure `494068` mode selector matches16,384 combinations of the original
source slice, including its two capability-dependent alternate branches.
It requires five verified inputs from the omitted COM/config path before a
native session may use the result. The `4A1CB4` record's `+0` identity was
clarified as the address of the owner handle cell, not the descriptor pointer.
A new checked decoder links that record's `+0x44` upload slot to the slot's
`+8` legacy device token, while retaining the native resource lease as a
separate identity. The original upload commit depends on a Direct3D device;
no slot is declared valid from an unverified zero or a native GL texture ID.

The earlier `4A6900` image oracle had stubbed its `494ED4` callee and counted
only six tile packets: 18 events per draw and 2,304 across128 cached draws.
The full pinned callee emits an unconditional background texture-bind event
first. The corrected oracle now compares **19 events per draw, 2,432 total**
across128 draws and512 early exits, plus both full cache words, in optimized
and sanitized builds. A separately marked test-only jump verifies the same
post-creation material continuation after bypassing COM resource creation;
it does not validate creation, upload, or device effects. The image helper
requires caller proof of completed creation for that route. The scope of the
N025 JSON result has been annotated rather than silently replacing its
historical number. See NATIVE-MATERIAL-MODE.md, NATIVE-TEXTURE-SLOT.md,
NATIVE-MATERIAL-TRACKER.md and
`evidence/stage3-native-material-checkpoint-3.json`.

The direct textured callback `499138` remains disabled until the native
session owns source-backed capability selection, material initialization,
ordered earlier hook transitions, upload-slot validity, and an established
depth-write state. Its wider material/stipple pixel behavior also needs
bounded comparison before user-facing use.

## N027 — loadout timing and live native ownership (2026-11-01, in progress)

The user reported Mission 2 completed and saved, with no new gameplay fault
apart from excessive loadout weapon rotation. This is user acceptance of the
launched reference build, not proof of the direct graphics backend. The campaign
matrix records the report without inventing weapon, objective, or reload checks.

The loadout update at `427890` adds356 angle units on every rendered frame.
It now uses elapsed milliseconds with an explicit30fps reference assumption
(10,680 units/second). A copied Mission2 save reproduced the excessive speed;
the updated build measured roughly2,670 units per quarter second. The private
12-second run closed normally with no X errors. Evidence:
`local/stage3/loadout-spin-fixed-host-2/`. See LOADOUT-SPIN.md for clock-wrap,
object-reset, long-gap and fractional-step behavior. No global frame limiter or
simulation-rate change was introduced.

The direct session now owns material initialization, scene transitions and
ordered primitive state. Native capabilities are explicit alpha blending and
RGBA texture modulation; alpha stipple is disabled by this native policy rather
than claimed as an observed historical HAL. The source mode selector derives
blend pairs; native initial texture binding is0 and depth-write is1, while the
original initial state disables depth tests. The original resource handle,
registration index, logical binding token and GPU image are distinct identities.
TEX registration indices are mirrored into the leased descriptor snapshot and
original logical memory without manufacturing a content revision.

Flat shading now selects the first vertex and affine UV interpolation follows
the material perspective flag. Keyed texels are discarded before vertex alpha
modulation, so low-alpha keyed effects remain valid. Focused native pixel tests
cover these paths with optimized and sanitized builds (0 and4 samples on this
Mesa driver); explicit unsupported sample requests remain failures. This is
component evidence, not original hardware rasterization parity.

Linked textured callbacks `498430/498440/49A668/49A678` now have a direct original
comparison:32,768 cases and105,298 ordered material events pass both optimized
and ASan/UBSan runs. This corrected a real ordering distinction: the lit family
changes blend and key state before flat shade, while the fullbright family
changes shade first. Their vertex alpha is retained even when the global
opacity switch is off because keyed textures may independently enable blending.
The same oracle compares linked positions, UVs and packed colour. Evidence:
`local/stage3/linked-textured-original{,-asan}.json`.

The indexed UV domain was corrected using original upload scale
`width/(255*atlas_width)`, which becomes1/255 for individually owned native
images. The optimized original oracle passes8,192 cases/146,216 vertices.
Previous fixtures that arbitrarily supplied1/65535 to the registration record
were insufficient proof of the live upload contract.

Private direct-native flight now runs through loading, steering, firing,
pause/resume and clean window close. The original loader only registers TEX
metadata; native decoding/upload now happens on first draw. This avoids rejecting
the malformed but unused `domestar` descriptor during registration. Strict
validation remains at use. The final general-polygon callback is implemented,
bringing the guarded primitive inventory to45/45. This is source coverage,
not proof that every campaign path has executed.

`local/stage3/native-session-flight-accept-02/` records a47-second640×480
native mission regression, normal exit0 and hardware-free isolated stereo audio
(3.53 million nonzero samples). The original simulation clock remained unchanged
through pause and resumed afterward. A zero-height HUD quad found during the
first flight attempt is an original no-draw case, now preserved for49D0B4 and
49DA44; optimized and sanitized original-body comparisons include those cases.
The apparent menu-glyph orientation issue also occurs in the reference build
and original artwork; no unsupported flip was introduced.

The original indexed-depth family can use a positive depth bias of150625.
The earlier32767 native validation domain rejected this valid source case. The
native domain now covers positive signed32-bit depths, with8,192 cases and
146,216 vertices checked against original output including the larger bias.
It remains a native projection mapping, not historical device rasterization
certification.

## N028 — native enhancements and selected-resolution acceptance (in progress)

The native SMAA module uses pinned MIT-licensed upstream shaders and lookup data,
with direct owned OpenGL passes. Gameplay→frontend→gameplay pixel tests prove
that menu AA remains off and gameplay AA returns. Exact2× RGB8/depth24 allocation
and material pixels pass on the host Intel Iris Xe GPU. Xvfb software GL rounds
that allocation to4× and is correctly rejected for2× gameplay. See NATIVE-SMAA.md
and `local/stage3/material-pixels-host-2.txt`; no wrapper or vkBasalt is used.

Native frontend command reuse preserves ordered draws, original highlight pulse,
shortened lists and texture-update ordering. Optimized and ASan/UBSan pixel
checks pass; presentations and reused draw counts remain distinct. See
NATIVE-FRONTEND-CACHE.md. Native SDL controller/rebinding support is implemented
and virtual-device tests pass; physical device behavior requires a user test
if that optional, default-disabled feature is used.

The C036 optional same-size resource-ID override loader is ported at the actual
completed resource-load seam47FAE6. It retains the closed catalog, original
identity/CRC/relocation guards, atomic invalid-pack fallback and default-disabled
choice. No new font artwork is supplied. Parser, source-integration idempotency,
identity gates and every truncation length pass; see NATIVE-RESOURCE-OVERRIDES.md.

Ordinary `Renderer=opengl` selection is wired while the installed choice remains
reference pending acceptance. Native aspect selection validates matching logical
scene dimensions and letterboxes the output; frontend remains4:3. Unsupported
16-bit native output fails explicitly. The prior TextureFiltering key is retained
as retired; native TextureFilterMode selects the actual sampler. Configuration
edits and original campaign saves are preserved.

A full shared build passes82 tests. Actual selected3200×2000 gameplay exposed a
missing dimension hook: the large output window alone did not change the original
640×480 scene. Dimension selection is being bound at the two source mission
setup calls, including all five copies of one site. Generated native calls use
a placeholder return address, so stack-based caller identification is invalid.
The corrected source callsites now produce actual3200×2000 native gameplay,
Hor+ focal1917 and exact2× MSAA on Intel Iris Xe. Both private Wayland and X11
49-second probes pass with original stereo audio and copied saves. The X11 log
records `phase=game logical=3200x2000 drawable=3200x2000 samples=2`, with memory
about428MiB late in that bounded run. Frame22 is RGB output with more than256
colours; the source indexed textures themselves remain authentic. Evidence:
`local/stage3/native-wayland-highres-msaa-03/`,
`local/stage3/native-gamescope-x11-highres-02/`, and
`local/stage3/native-fullcolour-capture.json`.

Longer lifecycle, optimized-build, clean-regeneration and optional C060 shadow
checks remain in progress. This entry is not a completed Stage3 handoff.

## N029 — frontend ownership and final lifecycle corrections (in progress)

The first high-resolution gameplay captures were correct, but full-size menu
captures exposed a separate regression: logical menus had also become3200×2000,
leaving their original640×480 content in the upper-left. The two shared mode
setup calls run for both phases. An initial selected-mode-index discriminator
was rejected after tracing the same index3 in both transitions. Pinned original
callers457E33 (game request) and42848E (frontend return) now carry explicit
ownership into dimension selection. A component case covers game index0 and
frontend index3, so numeric mode values cannot accidentally choose the phase.

`local/stage3/native-mode-owner-accept-01/` proves full-size logical640 menus
and3200×2000/MSAA2 flight. Returning to frontend640 exposed an unregistered
sprite after renderer reinitialization. That run aborted and is not lifecycle
acceptance; the resource-registration lifetime is being repaired before handoff.
Its bounded optimized flight intervals recorded roughly40–55 completed
presentations/second at the chosen resolution, with mixed actions/camera states.
These are interval observations, not a controlled performance benchmark or a
minimum-frame-rate promise. The FPS overlay independently measures successful
swaps over half-second windows, while ten-second diagnostics report cumulative
counts; neither uses simulation ticks as its timebase.

The native C058 port now also skips presentation of an exactly repeated menu
command stream, waits4ms, and refreshes after one second or SDL expose/restore/
focus events. Changed pulse colours draw and present normally. The event watch
sets only an atomic request; all GL work remains on its owning thread. Hidden
Intel pixel checks verify exact image reuse, skipped swaps, expose and periodic
refresh, changed command lists and texture-update ordering. SMAA game/menu/menu/
game checks retain four submissions but three actual presentations and restore
gameplay AA. ASan/UBSan passes the updated cache/presentation fixture; leak
tracing is disabled for the driver fixture. Evidence:
`local/stage3/frontend-idle-host-2.txt`, `frontend-idle-asan-host.txt`,
and `smaa-idle-host.txt`. These are component checks, not desktop focus acceptance.

Optional C060 live testing found substantial unused work:1,367 receiver meshes
but119 exact visible player records. Mesh construction is now lazy at the exact
record, once per updated pose, retaining original update/queue calls. A separate
source review identified a16× depth-unit mismatch between absolute receiver
coordinates and original projected geometry. XY ratios alone looked plausible;
actual depth/occlusion needed correction. Final pixel and timing checks continue.

The current user's Mission2 save (SHA256525152239cb5813ff18f8fb98096f727a4603d1c3502797120f0e1656f87aea7),
CFG and INI are recorded in `local/stage3/pre-native-default-manifest.json`.
Private tests use copies. The normal renderer choice remains unchanged until
final acceptance. No original media, synced sources or system audio settings
were modified.

The optimized candidate217cce78 passes84/84 registered host tests with no skips.
Texture registration now follows the original2048-record array (index0 reserved),
the native TEX cache holds2048 records and the GPU registry has2303 usable slots
for TEX plus frontend/movie images. Bounds, stale-token rejection and1100
simultaneous GPU images are tested. This capacity correction does not substitute
for correct release on mission transitions. An optimized repeat-load probe
exposed a remaining lazy frontend sprite path that a Debug run did not reach;
that failure is being repaired before accepting lifecycle or changing defaults.

The current save contains two occupied slots. The original menu independently
shows slot2 at LevelCompleted2 with6/7 objectives,14 enemy kills,1 civilian kill
and72% hit ratio. Slot1 loads M2 and runs49seconds at3200×2000 with isolated
stereo audio. Loading slot2 instead aborts at native4A1CB4 because the original
allocator reuses a cached TEX address before flight. This is a newly found
resource-lifetime defect, not failed campaign progression by the user. Both
private runs used copies; original save hashes remain unchanged. The failure
and positive first-slot evidence are retained separately in
`evidence/stage3-current-save-interim.json`; final acceptance remains open.

The same optimized217cce78 executable using the original reference renderer
survived the identical private X11 flight/return sequence through70seconds,
showing the campaign menu at62/68seconds. This isolates the return fault to
the direct-native resource path. The run was ended by private compositor
cleanup, not a normal Quit: `local/stage3/reference-return-compare-01`.
The ordinary launcher now includes native renderer guard diagnostics in its
saved short crash summary, alongside the complete crash register/call trace.
The existing controlled-crash suite passes with the new summary regression.

The allocator-address repair now passes actual current-slot2 load and M3 flight
on optimizedd0e01274. The native cache clears a historical CPU-address mapping
only after a read-only OEM ownership check proves replacement with no lease;
it retains the old handle/GPU image for valid original slot users. Live/unknown
aliasing still fails. Focused optimized and ASan/UBSan tests pass. The49-second
Wayland flight has selector2,51objects/70events,3200×2000 RGB8/MSAA2 and3,764,250
nonzero isolated audio samples; no crash, owned cleanup complete. It ended with
compositor cleanup, not normal Quit. See `evidence/stage3-mission3-entry.json`.

A read-only shadow depth probe found scene depth1.0 at on-screen shadow triangle
centroids before submission, while shadow depth was0.99920–0.99931. The optional
shadow pass runs before receiver ground geometry, which can overwrite it. A
source-backed later world pass is being implemented; disabling depth testing
or adding arbitrary depth bias is not an accepted fix.

The retained per-handle image/token prototype survives the former return abort,
but visual acceptance failed: the campaign menu showed opaque green glyph
backgrounds, warm artwork and oversized FPS. Root inspected the actual log and
found `phase=game logical=640x480 samples=2` after the explicit frontend return.
The frame classifier used only5324AC bit0 even though that bit can remain set
in the campaign menu; the mode owner already identified frontend correctly.
The phase fix and transparent-glyph cause are being verified before acceptance.
This is why a normal exit or absence of a crash alone is insufficient.

The return-menu defect is now resolved at its source. Original494D84 calls
4A09D0 at494D93 on every frame, rebuilding the18-state device baseline from
current scene globals. The native path had done this only during494068 setup.
A mode changed outside an active frame therefore left stale additive ONE/ONE
blend factors, even though the menu's keyed texture decoded correctly: a
read-only histogram found transparent green texels and no opaque green texels.
The native frame now reapplies the original initializer projection, separately
from one-time capability selection. Logical texture0/depth-write1 remain
explicit native policy for states absent from that packet. Session regression
covers outside-frame mode changes and the frontend mode owner overriding a
stale5324AC bit. A private return capture now has transparent labels and selected
blue artwork: `local/stage3/native-return-frame-material-01`, frame62.

The optional shadow now snapshots bounded geometry at the exact player record
and submits at original458A44, after world geometry and before cockpit/HUD.
Same-frame readbacks prove a receiver footprint, without disabling depth tests
or changing bias: the chosen3200×2000/MSAA2 run darkened4,595 pixels with zero
brightened. Changed sample pixels persist through frame end. Frame/phase resets
and exact model/slot rechecks prevent stale geometry crossing a transition.
Final timing and repeated-load/normal-exit checks continue.

The Stage3 source/template renderer default is now OpenGL in preparation for
clean rebuilding. This does not overwrite the live INI: its existing reference
choice, save, CFG, startup state and application-menu file still match the
pre-migration manifest. The ordinary launcher migration follows final checks.

The full optimized host suite passes84/84 with no skips on9827d94a, followed
by14 hidden Intel GPU fixtures at exact2× MSAA. The broader manual suite caught
a shader regression outside the registered tests: diffuse tint had become
screen-linear despite the existing unequal-depth perspective-colour contract.
Perspective tint is restored; first-vertex flat tint and the independently
selected affine UV path remain. The non-square sprite test also sampled exactly
on nearest-filter texel boundaries, giving driver-dependent neighbouring texels.
Its fixture now assigns matching colours to those horizontal pairs, retaining
the independent coordinate oracle and checks of every output pixel. No game
texture, sampling mode, coordinate offset or tolerance was changed for that test.
The all-target build also required bounded guest-dispatch stubs in the synthetic
bridge fixtures after shadow frame hooks introduced the additional link path.
Clean-build candidate01 was interrupted before acceptance so corrected fixture
source can be regenerated from an empty directory. See
`evidence/stage3-renderer-component-final.json` and
`local/stage3/final-host-validation-02`.

The user explicitly confirmed the normal shortcut's Options click opens Options.
Identical synthetic clicks selected New Mission in both private reference/native
probes; no input semantics were changed on that basis. Optimized9827d94a now
passes mission/menu/mission lifecycle on X11 and Wayland. The latter also returns
to the main menu and exits through Quit Game with ExitProcess(0), followed by
complete private compositor/audio cleanup. No normal user game was running at
the pre-activation process check.

Clean candidate02 stopped before compiling because recomp_0025.c differed only
in loadout_spin.h include placement. The header contains declarations only, and
removing its sole include line made both files identical. The current generated
file was aligned with the deterministic fresh-lift ordering; no source/script
behavior changed. Candidate03 repeats the complete clean check. The previous
normal executable and INI are retained under local/stage3/pre-native-activation.

Final ordinary-launcher testing on newly compiled96642497 reached the original
weapon loadout but aborted during the scripted return sequence: unresolved
scheduler callback43B7C0 from40114C. This target is absent from both the prior
optimized9827d94a and the fresh executable, so it is not evidence of a compiler
regression. The original instructions exist under an incorrectly discovered
overlapping body, but require their own correctly decoded entry and dispatch
record. The crash logs and short summary were successfully saved under
local/play-runs/20261102-000123-v99gespg. Activation remains withheld while the
exact guarded callback integration and broader scheduler-target audit run.

Clean03 reproduced all178 generated files and the prepared snapshot, then built
all targets. Its suite failed the shadow integration fixture because that test
hardcoded the live local/baseline executable path, absent from a fresh directory.
The fixture now accepts GP_ORIGINAL_EXE; the clean runner supplies its already
hash-verified original input. Both explicit-input and normal local-path tests
pass. Three GPU tests were expected skips under SDL dummy. Clean03 is retained
as a failed attempt, not clean acceptance; the final repaired source will be
regenerated and compiled again.

The bounded scheduler audit distinguishes insertion401054 (stores input EAX at
node+0xC) from removal4010DC. All23 immediate insertion targets now have dispatch
entries. The shared42C9CD call receives431428 or431B78; both are dispatched.
The43B7C0 target has four distinct insertion sites and two removal references,
all now guarded by original instruction and callsite bytes. This is a bounded
static audit, not proof of dynamically computed callbacks in every mission.
Commit02efb84 restores the exact original447-instruction callback and adds a
registered regression requiring the real generated entry, bringing CTest to85.
The prior component, graphics and lifecycle proofs are retained with their exact
build identities; clean04 and the final actual-launcher rerun use repaired source.

The new callback CTest initially selected system Python, which lacks the pinned
Capstone dependency. Commit1719302 runs that test with the project .venv Python.
Clean04 was interrupted and retained when this test-only input changed; clean05
froze the complete repaired source. The subsequent user interruption stopped the
normal compiler before linking, while clean05 survived. On the user's request
to sign off, normal compilation resumed from its existing objects, and clean05
again reproduced all178 generated files before the fresh build. No final-source
activation or full-campaign claim was made from the interrupted attempt.

## Stage 3 final engineering acceptance — 2026-11-02

On the user's instruction to sign off, final source1719302 completed all gates.
Normal executable182e31e1 passed85/85 host CTests without skips and14 additional
Intel GPU fixtures at exact2× MSAA. Independent clean05 reproduced178 generated
files and the expected snapshot, built all targets and passed82 tests with3
expected dummy-display GPU skips,0 failures and no input/source drift.

The actual ordinary launcher with the exact activation candidate entered native
3200×2000/RGB8/MSAA2 Mission1 flight, returned to campaign frontend and exited
through original Quit Game/ExitProcess(0), with no crash log. The old loadout-back
sequence independently returned to the frontend and survived92seconds without
callback failure; it ended by private compositor cleanup. The first run provides
normal-exit evidence. Private nested audio recorded5,137,845 nonzero samples.
A15.8FPS capture under concurrent build load is not a desktop benchmark.

With no game process running, atomically activated the already-tested INI:
reference→opengl, refreshed comments, explicit disabled Shadows defaults.
All other parsed choices were preserved. User campaign save, original CFG,
prepared snapshot and desktop shortcut hashes are unchanged. The previous
binary/INI are backed up in local/stage3/pre-native-activation. The installed
ordinary launcher --check passed. No extra runtime/source changes were made
after final tests; only acceptance documents and curated evidence were finalized.

See STAGE3-ACCEPTANCE.md and evidence/stage3-signoff.json, plus final component,
ordinary-launcher and clean-build evidence. Campaign progression is the user's
testing; Windows implementation/testing is deferred. Optional device/craft cases
and broader hardware/performance retain their documented evidence boundaries.
The repository stays local-only; no remote publication or installer is implied.

## Graphics profile adjustment — 2026-11-02

At the user's request, disabled AA and AF in the live native INI and made the
two switches adjacent and plainly commented in both the live file and tracked
template. `ModernAA=off` disables gameplay MSAA/SMAA; `Anisotropy=1` disables
AF. `TextureFilterMode=bilinear` retains ordinary smoothing. The retained
`MSAASamples=2` only applies if AA is later switched to `msaa`.

The prior live INI is backed up in `local/stage3/pre-aa-af-off/`. Native config
validation and the ordinary launcher check mode pass with the new file. The
game executable, campaign save, original preferences, prepared snapshot and
shortcut were not changed. The prior Stage3 sign-off runtime remains evidence
for its exact earlier INI hash; no new gameplay/performance claim is made for
this settings-only change. See `evidence/graphics-aa-af-off.json`.

## Nearest filtering, dense-scene performance and graphics menu follow-up — 2026-11-02

At the user's request, the live INI and tracked template now put the three
graphics switches together: `ModernAA=off`, `Anisotropy=1` and
`TextureFilterMode=nearest`. Both files match; the prior live INI is retained
at `local/stage3/pre-nearest-filter/GPoliceNative.ini`. The native config check
and ordinary launcher check pass. This change removes bilinear filtering in the
direct GL texture sampler; `MipmappedFiltering=true` does not override nearest.

The user's ordinary desktop run in
`local/play-runs/20261102-084654-fmphqz1k/run.log` independently confirms the
reported slowdown. At 3200×2000, with AA samples zero and VSync off, a lighter
view sent about 2,200–2,800 draws per frame at 101–137 FPS. A sustained dense
city view sent 9,187 draws/17,891 triangles per frame at 26.8–28.5 FPS for
more than two minutes. This is not a controlled comparison against the earlier
wrapped Windows renderer or the exact same camera in a private run. The user's
chosen view distance and detail were preserved.

An opt-in `GP_RENDER_PERF=1` logger samples ten-second render intervals without
changing default behaviour. An isolated, silent 3200×2000 flight with nearest
filtering measured draw submission as the largest timed part of a light-view
frame. A depth/blend state-cache trial did not improve that run and was removed.
Packing each draw's vertices and indices into one staging upload reduced GL
draw-submission time at about 1,323 draws/frame from 3.36–3.46 ms to
2.02–2.03 ms, and the measured rate rose from 207–213 to 272–273 FPS in the
same private action sequence. Both recordings looked upward through the dome;
that result must not be presented as a city-view FPS result. The new upload
preserves vertex/index order and material/error checks, guards allocation
sizes and frees its staging buffer on renderer close. All 85 host CTests pass.
An additional down-pitch private flight entered a dark near-surface view with
about 1,100 draws/frame, so it also did not reproduce the user's 9,187-draw
city view. The ordinary launcher still needs a user city-view check for this
new build; neither 120 FPS nor a specific city gain is claimed.
See `evidence/native-performance-investigation.json` for build identities and
the remaining city-view measurement boundary.

The user's Graphics Options screenshot shows Filtering, Haze, Anti-Aliasing
and Lensflare as Unavailable. In the original menu, the native launch's
software-mode flag causes the draw and navigation paths to disable these rows;
hardware capability bits add further conditions. Merely painting the words as
available would leave navigation and GL behaviour disconnected. The wrapped
version reportedly greyed only Anti-Aliasing. Filtering works through the INI
but its original menu row is not yet connected to the native sampler. Haze and
Lensflare need effect and persistence verification before restoring their
controls. This is a discovered menu integration gap beyond the earlier bounded
Stage 3 sign-off; the graphics menu has not been represented as fixed.

## Microphone-directed stationary city and edge-clipping repair — 2026-11-02

Reviewed the user's 90.944-second `2026-11-02 09-16-39.mkv`, extracting only its
Mic stream locally with whisper.cpp. The spoken instructions require a new
Mission 1, no propulsion, and camera turns; the clip also identifies texture
squeezing at screen edges. The time-aligned review is in
`docs/VIDEO-AND-PERFORMANCE-20261102.md` and
`evidence/native-video-review-20261102.json`. Original media is untouched.

Reproduced the dense starting city with menu inputs only. The previous tested
build 5cb9f5dc measured 34.4 FPS / ~7,528 draws per frame in this private 3200×2000
run. A texture handle index removed repeated 2,048-entry scans. Checked grouped
geometry reads and one 16-byte material mirror write reduce repeated callbacks;
the original bounds/ownership checks remain. GPU geometry now commits only its
counted spans instead of clearing/copying capacity for 256 vertices per face.
Adjacent exact-compatible gameplay packets are combined in a bounded queue,
preserving order, depth/blend/fog/texture state and explicit mutation/readback/
suppression/frame flush boundaries. Logical packets and GL draws are separate
counters. There is no primitive sorting, detail/distance reduction, wrapper,
shader colour workaround or FOV change. A guest-reservation search experiment
was reverted because only 15 ranges were present and it showed no clear gain.

The exact same intermediate binary measured about 49.7 FPS with batching off
and 67.2–70.2 FPS with batching on. Final compact-decoder candidate 25c4b0f4
measured 82.8–83.9 FPS with coarse per-call timing enabled; an independent repeat
without that extra timing measured 77.3–80.9 FPS. About 7,500 logical packets
become 2,250 GL draws. These are private Intel Iris Xe/OpenGL measurements, not
a controlled comparison to the old Windows wrapper or a 120 FPS claim. The
remaining roughly 8.5 ms outside measured GL submission still includes original
scene work, checked geometry/material processing and native validation.

Both indexed and linked textured GPU paths now retain projected XY and let
homogeneous clipping interpolate UV/reciprocal depth. The exact OEM decoders
remain for differential tests. Analytic perspective-gradient pixel fixtures
cover left/right edges at 4:3 and 16:10; same-position camera-turn captures were
reviewed in both old and final builds. Traffic and vertical hover vary, so these
whole-game captures are not pixel-identical replays.

Final gates: 88/88 host CTests pass without skips using offscreen Mesa software
GL; actual private gameplay uses Intel hardware GL 4.6. Batch A/B pixels are
identical across transparency/order, texture lifecycle, readbacks, suppression,
lines, capacity splits, frame boundaries and deferred error/reopen checks.
Sanitized OEM indexed 8,192 cases / 146,216 vertices and linked 32,768 cases / 105,298
material-event checks pass. Compact GPU decoding passes ASan/UBSan. All 13
pinned framework patches verify; normal config and launcher check mode pass.

The final 166.8-second silent private run delivered all 34 actions, observed
headings 0/315/45 and pitches ±60 with fixed horizontal position, returned to
the frontend and exited via original ExitProcess(0). No crash log; all owned
audio/display processes cleaned up. Save/config/INI hashes are unchanged. The
ordinary G-Police Recomp shortcut targets the tested executable in build/.
Full hashes, raw interval records and runtime evidence are in
`evidence/native-city-performance-20261102.json`; rollback executable/INI are
in `local/perf-deep-20261102/baseline/`. Normal AA off / AF off/nearest choices,
controls, full detail and atmosphere distance are preserved.

Campaign progression remains user testing, Windows remains deferred with new
port notes, and the earlier original-menu availability gap remains open. No
remote publication or installer was created.


## 2026-11-02 — combat colour crash, keyed effects, further city throughput

Fixed the reported SIGABRT in the user's build 25c4b0f4/run
`local/play-runs/20261102-100534-d3oc5swq`. The OEM sprite instructions accept
full 32-bit colour words and shift/OR them into packed colour; rejecting values
over 255 was incorrect. Native sprites now preserve the original channel spill
and full-word blend comparison. Tinted sprites and direct quads use the same
semantics. UI material gates also compare the full alpha word separately from
its packed byte. Original-code oracles pass 2,048 sprite, 16,384 tinted sprite,
4,096 direct quad and 24,576 UI material cases. Pointer/geometry checks remain.

Reproduced and traced the reported blue effect squares to a keyed TEX palette
entry `(4,4,252,0)` under additive ONE/ONE blending, which ignores texture alpha.
Owned texture key metadata now reaches native material resolution. Keyed
additive draws use the existing texture-alpha cutout before fog/depth. Original
logical state, decoded palette RGB and source assets remain unchanged. A new
full decode/upload/material/draw pixel regression tests colour, nonblack fog,
depth occlusion, alpha 127, and genuine unkeyed blue. The cyan horizontal strip
seen during review was confirmed by the user as landing-pad animation; preserved.

Reduced repeated checked material/view/global reads without frame caching.
Added a bounded ordered geometry upload stream across material/texture changes;
all draws retain original order and state. Capacity, oversize, texture lifecycle,
readback, suppression, frame and teardown boundaries flush correctly. Four-way
batch/stream pixel comparisons pass, including capacity splits and error/reopen;
ASan/UBSan also pass. No resolution, detail, distance, FOV, or simulation changes.

Controlled private 3200x2000 city measurement this session: prior binary
66.6/68.8/69.3 FPS, same grouped-read candidate stream off 66.4/72.5/73.4,
stream on 85.7/91.3/93.7. Final release steady intervals 88.9/93.7/90.3/92.6.
GL submission dropped from about 4ms to 1ms/frame. Roughly one-third overall
improvement in this scene; not a Windows-wrapper comparison or 120FPS promise.
No heavy builds/tests ran during stationary measurements; traffic/hover vary.

Final binary SHA-256
`a493ae56b59e0dda12b538cbcb1cc0a1c8c19c083d6261fe82e55b59aed195eb`
is installed in build/ and used by the unchanged G-Police Recomp shortcut.
89/89 CTests, all 13 framework patches, config and launcher checks pass.
Exact-release silent private gameplay ran 166.9 seconds, delivered 40/40 inputs,
rendered repeated cannon fire/impacts, observed pause/resume, and exited via
original ExitProcess(0). No crash; all owned audio/display/game processes cleaned
up. User saves/config/INI hashes are unchanged. Temporary diagnostic code was
removed and the rebuilt normal binary matches the frozen tested release.

Detailed analysis/limitations: `docs/COMBAT-EFFECTS-PERFORMANCE-20261102.md`.
Hashes, raw intervals and capture/state evidence:
`evidence/native-combat-effects-20261102.json`.
Local rollback: `local/combat-fix-20261102/baseline/` (restores the known faults).
The exact enemy encounter was not replayed; campaign progression remains user
testing. Windows implementation/testing deferred; port notes updated. Earlier
graphics-menu availability integration remains separately open. Local-only work;
no remote publication or installer.

## 2026-11-02 — screen-edge correction and native baseline adoption

Reviewed and preserved the user's 24.284-second 3200×2000 recording
`2026-11-02 10-48-25.mkv`; its microphone stream is digitally silent. Frame and
media hashes are in `evidence/native-edge-video-20261102.json`.

Fixed remaining native flat/Gouraud/general-polygon viewport clamps while
retaining exact OEM decoder APIs for original-code comparisons. GPU submission
now preserves offscreen projected positions. Reached material tracing exposed
another cause: original state 4=0 selected affine UVs for varying-depth world
surfaces. An explicit projected-3D material adapter selects perspective-correct
UVs for all three textured 3D families while preserving the logical state and
ordinary UI/sprite policy. New full live-owner edge fixtures cover left/right
edges at 4:3/16:10; flat/Gouraud and general/widened-quad geometry regressions
also pass. A separate original-projection trace showed its sampled boundary
vertex correctly projects to x3199; no speculative upstream clamp or frustum
change was made. No detail, distance, FOV, culling or simulation reduction.

The complete final build passes 90/90 CTests. Sanitized OEM polygon comparisons
pass 24,576 cases / 603,614 vertices and general 49F330 passes 1,024 cases. All 13
framework patches and the normal configuration/launcher checks pass.
Final binary SHA-256:
`c92f6aee65f48a4180c0da2bdcac71bc5cb82310c8ccdcc57c76d13998e25efe`.
The user subsequently requested enhanced shadows, 2× AA and 4× AF for this build.
The live INI and tracked template now select shadows=true, MSAA 2, AF 4 and retain
nearest texture sampling; both hash to
`bb1996e8e36235e5901a8459ffa21b29e14195cc3c4e725280f4819e759486b0`.

The exact final release completed a 166.8-second silent private 3200×2000 X11/
Xwayland run with 67/67 inputs and 18 complete captures. It exercised camera
sweeps, a detached downward view, firing, pause/resume, frontend return and
original ExitProcess(0). The log confirms actual gameplay samples=2 and 999
matched enhanced-shadow mesh submissions. All owned audio/display/game
processes cleaned up; real stereo PCM stayed on the hardware-free sink. The
ordinary shortcut points to the matching tested build. User campaign save and
original CFG hashes remain unchanged; the INI changes were explicitly requested.
No new FPS improvement is claimed with this changed quality profile. The exact
user viewpoint and full campaign are not a replay acceptance result.

Native is now the sole development base. Copied and hash-verified 39 original
assets (681,809,699 bytes) into `local/oem-v1.19.2-game-data/`; all active asset
view links resolve there. The former view is preserved under
`local/edge-fix-20261102/data-view-before-native-base/`. No old mod, source media
or old launcher was changed/deleted. The current G-Police skill routing points
to this native repository; its pre-change copy is retained in the same local
experiment folder. Updated README, feature matrix, architecture, settings,
projection/material/geometry reports, testing, stage/handoff pointers and
Windows notes; dated historical identities remain intact.

The enhanced shadow was already natively implemented, not a missing port. The
remaining original-menu gap is Filtering/Haze/Lensflare availability and effect
control parity; native filtering/AA/AF work in the INI. Broader shadows/hardware
validation remains bounded; campaign progression is user-owned and Windows/
installers deferred. See `docs/NATIVE-BASELINE.md`,
`docs/EDGE-RENDERING-20261102.md` and
`evidence/native-edge-rendering-20261102.json`. Local-only commit, no publication.
Rollback executable/INI: `local/edge-fix-20261102/baseline/`, which also restores
the reported rendering faults and prior quality settings.

## 2026-11-02 — Native deferred-shadow suppression and near-black feather

Fixed the overlap reported by the user: enqueue-time suppression missed the
original shadow's later queue drain. Guarded source integration now wraps all
19 resolved `487988` draw callsites and suppresses only the exact prepared
player shadow, preserving original execution and failure fallback. Raised
opacity 210→250, strengthened core coverage and interpolated edge alpha across
triangles and clipping. Current Linux profile uses the tested appearance.

90/90 CTests and mesh/project/live ASan/UBSan pass. Private exact-binary Intel
OpenGL gameplay at 3200×2000 / actual MSAA2 completed 42 actions, eight captures,
pause/resume and ExitProcess(0), suppressing 8,952 original packets while
submitting 1,346 replacement meshes. The separate no-MSAA pixel fixture confirms
near-black core and soft edge; its Xvfb 2-sample request was rejected because
llvmpipe allocated 4. The actual Intel run verifies 2-sample operation. Saves,
original CFG and all live settings except requested opacity are preserved.

Binary `34a31f5652ab1e9b319c7b17567027dc0b46fd2c9895c32416b655986620f0e8`.
See `SHADOW-APPEARANCE-20261102.md` and
`evidence/native-shadow-appearance-20261102.json`. Rollback is under
`local/shadow-fix-20261102/baseline/`. Player-only, bounded Havoc live evidence;
user appearance acceptance, broader geometry/campaign and Windows remain open.

## 2026-11-02 — Native shadow/ship depth and tighter visible-surface shadow

Accepted the user's two screenshots as evidence of shadow/body overlap, building
overlap and moving fine seams. Native opaque world draws now write/test depth,
blends test without writing, and the cockpit starts its own overlay policy at
the original world-complete seam. GPU adapters normalize model-scaled depth
using the active saved transform (53E018+4A), retaining reference decoding.

Correct depth exposed collision/visible roof differences. The final native pass
collects bounded solid visible receivers, excludes the caster, and clips mask
cells directly against their triangles; resampling experiments that left gaps
are superseded. Continuous subpixel projection and shadow-only polygon offset
address joins/coplanar precision. The blur sigma is halved; opacity stays250.

Final binary `29e28a77a27b128257595a7f63edff069f8674bc425a2fb4979e4f5d049cca6b`
passes92/92 CTests, focused sanitizer checks and the private no-MSAA GPU pixel
fixture (near ship proxy remains in front of later building/shadow packets).
Final Intel MSAA2 roof run9 is a bounded37-second diagnostic; earlier run7
completed46 actions, eight captures, pause/resume and ExitProcess(0). User
saves/CFG/INIs are unchanged. Exact supplied close angles, broader geometry,
performance and Windows acceptance remain open. See `SHADOW-DEPTH-20261102.md`
and `evidence/native-shadow-depth-20261102.json`; backups and failed candidates
are retained under `local/shadow-depth-20261102/`.


## 2026-11-02 — Continuous hard player silhouette and F10

F10 now toggles both enhanced and original flat player shadows off/on, with
held-key/menu/focus guards and no saved-setting write. The user explicitly
requires vertical projection. Steep inclined receivers are eligible; perfectly
vertical walls remain parallel to downward rays, with no artificial wrapping.

The user rejected the initial unblurred65x65 mask as pixelated. It is superseded
by a continuous planar union of projected source triangles, with no raster
outline or alpha feather. Disjoint trapezoids preserve uniform near-black
opacity250 and are clipped directly to receiver planes. Existing captured
solid surfaces avoid redundant collision preparation; collision remains fallback.
Translation reuses the union, while craft/basis changes rebuild it.

Final binary `5a459feabefecc738f9e0cdd7bf044ed8371c8c101c7564a6ff14473e64f7b68`.
93-test suite plus focused exact-coverage/translation/slope/toggle checks and
silhouette/mesh sanitizers pass. GPU fixture:56 deep pixels, zero feather,
nearer geometry and scene depth preserved. Private Intel MSAA2 runs retain the
rejected coarse version, continuous-outline intermediate and final visible-first
candidate separately, each with ON/OFF/ON captures and silent audio/copied saves.
All live INIs/save/CFG preserved. Full findings, counters, limitations and hashes:
SHADOW-HARD-20261102.md and evidence/native-shadow-hard-20261102.json.
Rollback: local/shadow-hard-20261102/baseline/gpolice-native. User close views,
live steep-face crossings, overhang occlusion and Windows remain open.

## 2026-11-02 — Debug shortcut reassignment

The native Linux port now assigns F2 free camera, F3 HUD visibility and F4 session-only player-shadow toggle. These avoid the user's existing game bindings; camera speed brackets and keypad FOV stay as they are. F8/F9/F10 are released. The HUD path was verified in private cockpit and detached-camera runs before remapping. See `HOTKEYS-20261102.md` for final checks and preserved settings.


## 2026-11-02 — Allied, enemy and civilian vehicle shadows

The existing hard downward player pass is joined by an allegiance-independent
vehicle pass. Resolved archive identities cover 63 vehicle skins, city traffic
and additional vehicle bodies: 105 resource IDs, 102 distinct meshes and 1,588
archive locations. Live component poses and scales drive continuous silhouettes;
a bounded scene receiver collector, depth testing and world-complete submission
keep shadows on visible solid geometry and behind foreground hulls. Player-owned
parts are excluded from the additional pass. F4 toggles the complete effect.

94 CTests pass, including all source meshes in two poses and multi-caster lifetime,
deduplication, distant/contact receiver, scale and player-owner guards. ASan/UBSan
pass with LeakSanitizer disabled because of the tool's ptrace environment. Private
silent MSAA2 flights verify traffic submissions and F4 off/on. See
VEHICLE-SHADOWS-20261102.md and evidence/vehicle-shadows-20261102.json for exact
build/capture/cleanup evidence, bounded caches, source reproduction and limitations.
The normal native binary is rebuilt; user settings and saves remain preserved.
All-mission visual acceptance, offscreen casters, first-hit overhang occlusion,
performance guarantees and Windows remain unverified or outside this change.


## 2026-11-02 — Exact-output all-vehicle shadow optimization

Share player/scene receiver decoding, index the scene spatially, cache exact
source/pose silhouettes across instances, hash duplicate silhouette edges and
skip the unused player collision mask when visible receivers are available.
Hard opacity250 downward shadows and all caster/update/receiver eligibility are
preserved. Optional acceleration failures retain the original calculation.

95 CTests pass, including 612 source/pose/height comparisons against frozen
c2ecca2 implementations and identical output across 60 busy replay frames.
Measured shadow CPU preparation falls from 4.090 to 1.416 ms/frame (65.4%);
this is a CPU fixture, not a whole-game FPS claim. ASan/UBSan pass with leak
checking disabled. Private final MSAA2 flight confirms F4 off/on and completes
captures; its compositor aborts during forced cleanup, with no native child or
audio processes remaining. Normal-exit behavior is not established by that run.

The ordinary binary is rebuilt; INI/CFG hashes match their prechange manifest.
See SHADOW-OPTIMIZATION-20261102.md and evidence/shadow-optimization-20261102.json
for exact output, runtime, bounded memory, portability and rollback evidence.


## 2026-11-02 — Offscreen vehicle shadow continuity

The original visible-draw-only caster eligibility is superseded by model lifetime
tracking at47A2D8/47A2E4. Unseen OEM vehicle models resolve through resident or
unloaded archive identity without extra resource loads, refresh their current
poses through original47A59C, and contribute within the active draw distance when
their downward footprint reaches visible receiving geometry. Already drawn models
are deduplicated. The cache grows beyond256 contributing instances as required.
Hard opacity250, straight-down projection, F4 and exact receiver clipping remain.

96 CTests, registry/vehicle ASan/UBSan, generator reproduction and the previous
612 exact-output cases pass. Private final MSAA2 traffic captures show aircraft
shadows while the hulls are outside the view; trace samples add up to3 unseen
casters, with zero logged shadow build/overflow failures. F4 off/on works. The
targeted test compositor aborts during forced cleanup after captures, with all
owned children/audio removed; an earlier same-build flight cleans up with0.
Normal in-game exit and all-campaign inactive-model behavior remain unestablished.
See SHADOW-OFFSCREEN-20261102.md and evidence/shadow-offscreen-20261102.json.
Normal binary rebuilt, user settings/saves preserved; rollback source7d3d9bb.


## 2026-11-02 — Shadow receiving and geometry leakage

User screenshots establish geometry leakage and inconsistent smaller-vehicle
receiving. Replace slope-scaled decal offset with a constant one-unit depth
allowance; the old bias fails the new grazing-depth GPU regression. Capture
vehicle receivers with per-entity ownership, excluding the caster and attached
parts only. Exact first-hit clipping removes covered portions of lower collected
receivers. Keep hard opacity250, straight-down projection, selected distance/F4.

97 CTests, receiver ASan/UBSan and Intel MSAA2 pixel checks pass. The final private
silent traffic run completes F4 off/on captures, zero logged build/refinement
failures, compositor cleanup0 and no owned native/audio children. Ordinary binary
rebuilt; settings/saves preserved. Exact reported views remain user acceptance;
unsubmitted roof faces and cutouts are not recovered by the collected-surface
occlusion check. See SHADOW-RECEIVERS-20261102.md and its evidence JSON for scope,
hashes, bounded memory, earlier cleanup failure and rollback. GPU replacement,
Windows and installers remain deferred.

## 2026-11-02 — Documentation audit and required implementation guides

The user identified a documentation maintenance gap. Recent changes had dated
reports, but current entry points still contained old debug keys, visible-only
shadow descriptions, incomplete native activation language and historical
unintegrated renderer states. The audit inventoried the existing 89 Markdown
documents, reviewed affected current guidance against source and settings, and
corrected those contradictions without rewriting historical test outcomes.

[SHADOWS.md](SHADOWS.md) now provides a complete current implementation guide:
source-model and pose selection, offscreen lifetime tracking, geometric outlines,
receiving surfaces and ownership, first-hit clipping, world/cockpit layers,
CPU/GPU work, caches, capacity/failure behaviour, verification and recovery.
The [documentation index](README.md) provides direct routes and a complete
catalogue. Current controls, settings, material semantics, renderer guidance
and evidence pointers were reconciled; older reports have clear status notices.

The tracked [AGENTS.md](../AGENTS.md) and [documentation policy](DOCUMENTATION.md)
make detailed, readable implementation documentation part of completing every
change. The G-Police skill also routes future tasks to this rule. A journal entry
or evidence JSON alone does not satisfy it: maintainers must update the current
guide, affected instructions, evidence limits and links together.

This was documentation-only work. Link/source/consistency checks and the CTest
catalogue were inspected; gameplay, GPU fixtures and the 97-test suite were not
rerun. The executable, live settings, saved controls, tracked implementation and
conversation archives were preserved. See the
[audit report](DOCUMENTATION-AUDIT-20261102.md) and
[audit evidence (reference)](HISTORICAL-REFERENCES.md#ref-bd528ee01d74) for the findings,
scope, checks and identities.

## 2026-11-02 — GPU stencil shadows and further optimization

The native default shadow path now uses GPU stencil coverage. Vertex/geometry
shaders transform and project cached source meshes, combine downward volumes
and remove portions blocked by higher collected receivers. Final compositing
replays original receiver depth; the player shares the vehicle manager and its
original flat projection remains suppressed. Exactly horizontal receiving sets
use a direct GPU projection fast path. Exact pose bounds are shared and reused
for offscreen selection. F2/F3/F4, hard vertical silhouettes, opacity, selected
draw distance, source detail and antialiasing remain intact.

The [implementation guide](SHADOWS.md) explains the CPU/GPU division, counted
stencil batches, owner filtering, receiver replay, precision corrections,
resources, failures and CPU fallback. The
[dated GPU report](SHADOW-GPU-20261102.md) records why the first prototype needed
further optimization and why reconstructed blocker depth was replaced with exact
receiver caps. The documentation index, architecture, renderer, baseline,
configuration, testing and Windows portability notes were updated together.

All 97 CTests pass, focused ASan/UBSan checks pass, and real GPU fixtures pass at
0/2/4 samples. Accepted two-run means reduce CPU shadow submission by 55.5% on
cached flat roads and 87.3% with changing vehicles on slopes; complete shadow
work including synchronization/resolve falls 43.8% and 63.9%, respectively.
These are bounded shadow workloads, not whole-game FPS gains or pixel-identical
output claims. A private 3200×2000/MSAA2 traffic session completes F4 off/on and
owned-process cleanup with no shadow errors. Supplied exact views, all overlaps,
unsubmitted blockers, campaign and Windows remain outside that acceptance.

Normal settings/saves are preserved. `GP_SHADOW_BACKEND=cpu` selects the retained
implementation; prechange binaries are under `local/shadow-gpu-stencil-20261102/baseline/`.
Exact hashes, the final comment-only rebuild comparison and raw artifact paths
are recorded in the [GPU evidence (reference)](HISTORICAL-REFERENCES.md#ref-ba610d24771c).

## 2026-11-02 — ordered single-sample smoke experiment, default-off decision

Implemented a full-resolution diffuse-smoke layer in the native Linux renderer,
with fingerprint-based original texture classification, consecutive ordered
groups, RGB8 background-preserving blending and exact MSAA edge replay. AA off,
2×/4× MSAA and SMAA retain their normal final processing. The
[implementation guide](SMOKE-PASS-20261102.md) explains the component flow,
ownership, fallback, resource lifetime, rejected prototypes and reproduction.

Both streamed and direct GPU fixtures match reference pixels exactly in all
four AA modes, including resize checks; texture updates revoke classification
and frontend draws bypass it. All 97 CTests pass with the feature off and on.
Shadow GPU fixtures pass on the opt-in MSAA attachments. The 26 source image
identities reproduce from the owned archives. The private weapon-impact trace
registered no catalogued smoke, so it supplies no actual smoke FPS claim.

Final whole-frame GPU means in the 3200×2000, 64-layer fixture are 30.01 ms
original versus 60.64 ms separate at 2× MSAA, and 29.87 versus 87.93 ms at 4×.
AA off and SMAA also regress. This fails the user's end-frame-rate priority: the
feature stays disabled by default and the previous normal executable is restored
and hash-verified. The frozen candidate remains separate for investigation.
The source and settings guides, architecture, baseline, test instructions, index
and Windows notes reflect this status. Exact identities, raw artifact paths,
cleanup and unchanged user configuration/save hashes are in the
[measurement record (reference)](HISTORICAL-REFERENCES.md#ref-6565f3305c55).


## 2026-11-02 — Native loadout background replacement

Implemented the supplied 1448×1086 weapon-loadout composite through the native
frontend image owner, matched to resource 1464 / IMG pcwr by its original CRC.
The fifth pack entry preserves all four earlier records and existing development
layers. Original weapon models, selection, descriptions, pulse and 4:3 layout
remain active; no gameplay or user settings changes. The native reader retains
four-image-pack compatibility and the new builder reproduces exact pixels.

Five focused CTests, extended corruption/compatibility checks and ASan/UBSan
passed (LeakSanitizer disabled due sandbox ptrace). Private silent 3200×2000
Mission 2 loadout verifies cannon/IR selection and aligned artwork; owned cleanup
passed after termination, not a normal-exit test. Installed exact tested binary
and pack, preserving configuration/saves and unrelated working-tree changes.
Full implementation, hashes, limitations and rollback are in
[NATIVE-PRESENTATION.md](NATIVE-PRESENTATION.md) and
[evidence/loadout-art-20261102.json (reference)](HISTORICAL-REFERENCES.md#ref-90ff97a45933).


## 2026-11-02 — Export original loading artwork

Located loading1–4 TEX/PAL/BMP resources in the native port's owned OEM archives.
Exported original 128×128 transparent parts, joined GP logo, separate LOADING
label and a clearly labelled combined editing preview. Decoded pixels match both
archive-group copies; no upscaling or installed-game changes. See the loading
export section of [NATIVE-PRESENTATION.md](NATIVE-PRESENTATION.md) and
`local/exports/loading-screen-20261102/README.md` for provenance and the unverified
full-viewport placement limit.


## 2026-11-02 — Restored native weapons editor and level selection

Restored the hidden ammunition editor as F5 in pause and level selection as F6
at the main menu. The editor shows all 17 original counters, keeps Cannon
read-only, bounds changes and commits only on Enter; Escape discards changes.
The chooser exposes 35 campaign, five training and six secret levels as pending
practice choices. New Mission uses the original briefing/loadout/loader, and
returning restores the prior campaign selection and continuation. Buffered
input is consumed through release so Apply/Cancel cannot activate the underlying
pause/menu action. The original keyboard-versus-mouse mode is preserved.

The [detailed guide](DEBUG-TOOLS.md) explains ownership, exact integration,
bounds, source regeneration, diagnostics, rollback and limits. All 99 CTests
pass, including new transaction/selector and 43-seam integration regressions.
The [validation record (reference)](HISTORICAL-REFERENCES.md#ref-706d2a877e95) identifies the
build, actual private gameplay checks and owned cleanup. Early black special
level captures were taken during the original mission-entry transition; delayed
captures verify the settled world. No renderer workaround or diagnostic draw
instrumentation remains. Normal settings and saves are preserved; full campaign,
every secret objective and Windows remain unverified.

## 2026-11-03 — Developer-screen shortcuts moved off function keys

The normal native build now uses B for the weapons editor while paused and L
for level selection at the main menu. The former F5/F6 keys no longer open
these screens. The checked live preset and original saved keyboard controls
leave B and L unassigned; existing Q/E strafe, bracket camera-speed controls,
F2/F3/F4 and editor navigation remain separate. Future user rebinding may
change that collision check.

The native scan-code checks and visible hints changed together. All 99 CTests
passed. A private 3200×2000 Linux gameplay run observed L opening the selector,
Mission 2 entry, F5 leaving Pause alone, B opening the editor, Cancel preserving
IR ammunition, Apply changing it from 10 to 11, and resumed flight. F6 left the
main menu alone. The ordinary INI and saved CFG hashes matched before and after;
the test used disposable saves and owned silent audio with complete cleanup.
See [the current guide](DEBUG-TOOLS.md) and
[dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-a808874d0cf3). The previous
[F5/F6 validation (reference)](HISTORICAL-REFERENCES.md#ref-706d2a877e95) remains historical;
physical user keyboard behaviour and Windows remain untested by this private run.

The [feature guide](DEBUG-TOOLS.md#what-came-from-the-original-game) now also
separates the inherited ammunition counters, hidden editor/helper and original
mission flow from the two newly drawn Linux panels and their native state logic.


## 2026-11-03 — selected campaign progression and restored demos

Campaign selections now become the real starting point at New Mission. The original
successful-result, Save and Continue paths own progression thereafter, including
when `[Debug] LevelSelection` is disabled. Special training/secret choices retain
isolation. R/P in pause expose the original hidden recording/playback restart paths
through new confirmation/browser panels and bounded native files. The documentation
explicitly distinguishes new UI/file/safety code from original game machinery and
records the user's requested controller/joystick capture follow-up.

The final build passes 102 CTests and the sanitized original campaign oracle.
The final private Mission 2 recording replays all 1,480 steps with matching comparison hashes,
including mouse and both strafe directions. The first candidate diverged at 4 seconds:
the original attract-camera random-state consumption was responsible, and native
player replay now skips that branch. Private Load Mission on the preceding build reaches
Mission 2 briefing from an existing copied save with the selector disabled.
Cleanup completes and normal INI/CFG/save hashes are unchanged. Objective completion
plus full Save-file write UI, all missions/devices, full world-state determinism and
Windows remain outside this acceptance. Exact hashes, per-build distinctions,
failures and cleanup records are in [the evidence (reference)](HISTORICAL-REFERENCES.md#ref-4f0b5c624050).
See [campaign/weapon ownership](DEBUG-TOOLS.md), [demo implementation](DEMO-TOOLS.md)
and [testing procedure](TESTING.md).


## 2026-11-03: T time-stop with live camera tools

Implemented the user's requested time-stop on **T**, a currently unassigned
letter key. It freezes ordinary-flight simulation and scheduled events while
retaining F2 detachment, Space/up, left Ctrl/down, mouse look, keypad FOV and
F3 HUD/crosshair removal, with no camera/time-stop overlay text. T resumes;
Escape's pause menu nests without losing the frozen state. Held aircraft inputs
must release on resume, and mission teardown releases the clock owner.

The first private checks caught a real clock integration problem: the OEM main
loop calls resume every unpaused frame. Guarding all 36 copies of that call
preserves time-stop's last reference while allowing an Escape reference to drain.
The four ordinary simulation/event call sites are separately guarded; input and
rendering remain live. Demo capture/playback are excluded, and music and already
playing sound are not stopped. Full implementation, recovery and current controls
are documented in [Camera tools](CAMERA-TOOLS.md#time-stop), with exact observations
and binary identity in [timestop-20261103.json (reference)](HISTORICAL-REFERENCES.md#ref-e2471fdb5d32).

The final native build passed 103 CTests. Private Mission 2 gameplay verified a
fixed simulation clock/player/observed mission records while camera/FOV/HUD
controls worked, identical stationary pixels two seconds apart, nested Escape
pause and resume without catch-up. Normal INI, CFG and campaign-save hashes
were unchanged; all owned private processes/audio cleaned up. Existing unrelated
working-tree changes were preserved. Visible desktop, broad campaign and Windows
acceptance remain separate; no claim is made that these bounded checks cover them.

## 2026-11-03 — Continuous demo recording, playback transport and clean views

R now starts and stops recording during flight without pausing or restarting.
The fixed duration/step limits are removed, and common mission teardown saves an
active recording before closing, restarting or switching missions. Normal
campaign advancement and saving remain available while recording. Playback gains
a bottom bar with play/pause, five-second jumps and a draggable timeline; H hides
it and `[Demo] ShowControls` sets its initial visibility. C, mouse look, F2 free
camera and K/T playback pause remain available. Playback automatically hides the
HUD, cockpit and FPS, removes the old DEMO indicator, and restores the previous
HUD preference on exit.

The native journal reconstructs the mission history before an in-flight clip.
Streaming version-2 layout revision 5 stores action, scan, visibility-query and
outer animation events, while spectator controls own the displayed camera.
The original action, physics, event, animation and mission machinery remains in
use; the file format, journaling, UI, transport and spectator ownership are new.
The [current guide](DEMO-TOOLS.md) explains that boundary, storage/recovery,
controls and implementation, and retains both requested follow-ups: revisit
capture after controller/joystick improvements and add a visible Demo Playback
entry when the menus improve.

An earlier candidate replayed a long clip once but failed late rewind. Causal
tracing found that a stopped traffic car's orientation depended on the original
per-frame animation update; fast reconstruction omitted that update cadence and
later changed traffic avoidance and random calls. Journaling those animation
ticks and their visibility queries resolved the reproduced failure. The failed
candidates remain in [the dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-29ef73898f53).

The final executable passed 104 CTests and focused address/undefined-behavior
checks. Private offscreen Mission 2 runs recorded and replayed 91.012 seconds,
verified mouse pause/scrub, Home/End and direct late rewind, and moved the camera
while the simulation clock/player position stayed fixed. Inspected captures show
automatic HUD/cockpit/FPS/DEMO removal and independent bar hiding. A separate
Quit Mission run automatically preserved a 6.042-second recording with no partial
file remaining. All owned processes/audio cleaned up, and normal INI/CFG/campaign
save hashes were unchanged. Full world-state equality, every mission/device and
Windows remain unverified; leak checking was unavailable under the process-tracing
sandbox. The earlier restart-based demo and time-stop entries above retain their
historical behavior and test counts.

## 2026-11-03 — Loading artwork in the original layout

Installed the supplied 1536×1024 loading artwork in the native Linux port. The
logo and LOADING label use separate source crops fitted into the original
640×480 layout, preserving their proportions and the original spacing within
the centred 4:3 viewport. The supplied PNG is unchanged; separate SVG crop views
and layout metadata remain with the development assets. The sixth pack record
adds loading artwork without changing the five earlier records.

The original loading routine assumed retained framebuffer content after its
first draw. Native frames clear that content, so later progress frames previously
lost the emblem. An explicit loading scope now submits the two cached source
regions with each loading frame and ends at the routine return. The original
progress bar, timing and resource transitions remain in place. See the
[presentation guide](NATIVE-PRESENTATION.md#loading-replacement-and-frame-lifetime--2026-11-03)
for source coordinates, fallback behavior and rollback instructions.

Nine focused CTests and art/owner address/undefined-behavior checks passed;
leak checking was disabled. The pack reproduces byte for byte. Private
3200×2000 captures show stable artwork across advancing progress, and the same
build reached city gameplay without a persistent loading image. Normal settings
and saves stayed unchanged; all owned test processes/audio cleaned up. The
installed executable matches the tested candidate. Full-campaign, Windows and
visible-desktop acceptance remain unverified. Capture identities and earlier
missed/failed probe attempts are retained in the
[dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-6bd3b49e448c).

## 2026-11-03 — Individual explosion debris shadows

Fixed fragment shadows reusing a complete vehicle silhouette. Original debris
retains the parent SHP resource but selects one polygon and a local pivot. The
catalogue now preserves 4,538 compact polygon meshes across its existing 102
distinct shapes. Visible fragment draws and offscreen collection resolve that
selector, apply the original pivot conversion and submit only the selected
geometry. The GPU keeps reusable immutable source buffers. Hard defaults,
opacity, projection direction and offscreen orientation behavior are preserved.

All 104 CTests passed on the final implementation, including visible-fragment
area and actual-height ceiling checks. Catalogue reproduction, guarded integration, caster
address/undefined-behavior checks and six private GPU pixel cases passed. The
initial 85-second private gameplay run produced no debris samples. A final
65-second run exercised 19 fragment models with one or two triangles each,
confirming the actual game draw path uses individual polygons. Both runs cleaned
up owned processes, with normal settings and eleven save/profile files unchanged.
Full temporal visual acceptance and unseen-debris gameplay coverage remain open. No
rendering-cost benchmark was run. See the updated [shadow guide](SHADOWS.md),
[implementation report](SHADOW-DEBRIS-20261103.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-5373c336713d).

## 2026-11-03 — INI shadow modes and relative distance

Added `[Shadows] Setting=0..5`, `DrawDistancePercent=0..100` and
`OpacityPercent=0..100`. Opacity defaults to 70%, preserving internal alpha 179;
the old 0–255 Opacity key migrates on read unless the new percentage is explicit. The live profile
and template retain all vehicles/debris at full selected range (5/100). Shorter
ranges use a smooth opacity fade in their final 15%, including vanilla mode,
without softening hard edges. Visible, unseen and player casters share the range;
extra offscreen animation also respects mode/range. Runtime civilian ownership
and selected polygon geometry distinguish traffic and debris without guessing
from model names. Legacy Enabled migration and F4 behavior are documented.

All 104 CTests, six private GPU pixel cases and targeted address/undefined-behavior
checks pass. Setting-3/50% private gameplay reached city views and F4 off/on with
clean shutdown. A second setting-5/100% run captured gameplay and projection
suppression but its private compositor aborted during teardown; it is not counted
as a clean shutdown pass. Eleven save/profile files and unrelated INI values were
preserved. No rendering-cost measurements were made. See the updated
[shadow guide](SHADOWS.md), [implementation record](SHADOW-SETTINGS-20261103.md)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-416a77f194f3).

## 2026-11-03 — Cockpit completion narrowed to the marked regions

The first wide-FOV candidate added broad shoulders that the user rejected. The
replacement follows the subsequently supplied six marked regions: two original
side braces, two original lower sill strips/walls, and four plain closure faces
beneath the two console edges. Both aircraft select the same interior resources.
There are no broad side wings, new instruments or central backing.

The separate candidate and packed Blender file preserve the original cockpit
geometry. FOV 100 / 3200×2000 private gameplay and the marked-region coverage
fixture verify the requested extent; original mesh reopen checks and targeted
sanitizers pass. A source-hook adjacency conflict found by the full regression
suite was corrected by keeping the existing shadow scope intact. The
[feature guide](COCKPIT-COMPLETION.md) explains the data flow and limits, and the
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-ee5371307a4b) identifies exact results.
Normal executable/settings remain unchanged. User appearance acceptance is
pending; Venom was established through shared resources, not separate gameplay.

## 2026-11-03 — Close the two marked cockpit brace joins

Matched only four supplement endpoints to the original centre frame to close
the user's newly marked hairline gaps. Outer endpoints, all lower panels,
original mesh data, colours and face count remain unchanged. Both focused
cockpit CTests pass. Blender reopen validation confirms exactly four changed
vertices and matching shared endpoints. The [current guide](COCKPIT-COMPLETION.md#two-small-brace-joins--follow-up-on-2026-11-03)
and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-510f35047dec) record this correction.
Normal build/settings remain unchanged.

## 2026-11-03 — Consistent live cockpit, neutral joins and bottom closures

The supplied recording used the old normal binary. A separate candidate still
revealed a real OEM selection difference: straight-ahead flight omitted original
pieces that pause drew, including the lower access panel. The normal build now
uses complete opaque cockpit submission in both states. The original lower
translucent sheet caused the pink seams; it is skipped while completion is on.
The four small console faces draw after the original bottom lip, closing the
notches while retaining the user's preferred paused appearance. The ten-face
geometry itself is unchanged; no side wings or details were invented.

All 109 CTests pass, and private FOV 100 / 16:10 tests cover city views, pause,
resume, glass isolation and the normal executable. User saves, settings and
launcher are preserved. The pre-update binary is retained for rollback. See the
[current guide](COCKPIT-COMPLETION.md) and [exact live evidence (reference)](HISTORICAL-REFERENCES.md#ref-239c394d08d5)
for build identities, packet/pixel comparisons, cleanup and verification limits.

## 2026-11-03 — close the remaining canopy brace hairline

Reproduced the user's right-brace seam during private banked flight and added a
small longitudinal underlap at the two mirrored joins. Only four supplemental
vertices move; the accepted lower cockpit and original meshes remain intact.
Rebuilt the normal executable, passed both focused checks, verified banked
flight and fixed-pose pause/resume, and updated/reopened the Blender package.
User files were preserved and private cleanup completed. See the
[current explanation](COCKPIT-COMPLETION.md#banked-canopy-hairline--follow-up-on-2026-11-03)
and [dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-3e5809fa4476).

## 2026-11-03 — Optional player collisions with civilian ships

Enabled normal player–civilian contact across all eight ambient collision
classes, reused the original mission-ship deflection/sound and matched contact
health rules while retaining civilian destruction/respawn ownership. The new
`[Gameplay] CivilianShipCollisions` switch defaults on; false restores the
original masks on restart. See the [implementation guide](SHIP-COLLISIONS.md),
[change evidence (reference)](HISTORICAL-REFERENCES.md#ref-b0f69007a5a1) and
[original-branch checks (reference)](HISTORICAL-REFERENCES.md#ref-36c036112ad1).
All 110 existing tests and the subsequently added original-branch test pass.
Private flight and cleanup pass; visible civilian collision acceptance remains
open. Source, settings and original assets were preserved outside this change.

## 2026-11-03 — Billboard resource investigation

Identified the two supplied billboard images, decoded their original indexed
artwork, traced fixed mesh/animation references and compared mission resource
tables and Dome model dependencies. Shared artwork is reused across levels,
with authored level-specific availability and geometry. The segmented boards
use eight UV slices. See [the investigation](BILLBOARDS-20261103.md) and
[resource census (reference)](HISTORICAL-REFERENCES.md#ref-edbd5f97128a). No gameplay launch or
runtime/settings/save changes were made; exact screenshot pose and broad
mission visibility remain outside this static investigation.

## 2026-11-03 — Extra raccoon picture in sumo billboard family

Added the exact supplied 64×64 artwork to native texture ownership, guarded by
the original sumo bitmap and four palettes. A shared game-clock schedule retains
the original animated image and gives the raccoon an additional six-second
interval. Confirmed original ATX timing/selection routines and pause-aware
clock; no archive or generated-OEM edits were needed. Full suite: 112 passes;
final targeted texture checks: four passes. Isolated gameplay runs use copied
saves and silent audio. User said they will check; broad visual acceptance remains
pending. See [guide](RACCOON-BILLBOARD.md) and
[evidence (reference)](HISTORICAL-REFERENCES.md#ref-923bdaaf1e75).


## 2026-11-03 — Correct Mission 4 raccoon billboard recognition and orientation

The first implementation rejected most live sumo palettes despite exact bitmap
identity. Recognition now validates the descriptor and complete original bitmap,
allowing valid runtime palette changes and the static counterpart. A real
Mission 4 gate-side capture then exposed the unnecessary vertical row reversal;
the final upload preserves the supplied row order. The raccoon is visually
confirmed upright on the billboard to the right of the closed gate, with the
original sumo and other faces still present in the cycle. All 112 tests passed
for recognition, followed by the focused billboard test for final image data.
Private final gameplay/audio cleanup passed; settings, source image and original
archives remain preserved. Other missions and pause visual acceptance are not
claimed. See [the current guide](RACCOON-BILLBOARD.md) and
[correction evidence (reference)](HISTORICAL-REFERENCES.md#ref-716f5722371e).


## 2026-11-03 — Add Racc INI switch

Added `[Billboards] Racc=1` to the template and live native INI. `0` disables
the extra portrait and `1` enables him after restart; the parser fallback is 1.
The validated startup value passes through native session options to the existing
billboard selection gate. The diagnostic environment opt-out remains available
and cannot override an INI opt-out. Other user settings and saves are preserved.
See [the feature guide](RACCOON-BILLBOARD.md),
[native settings](NATIVE-CONFIG.md), and
[validation evidence (reference)](HISTORICAL-REFERENCES.md#ref-922faa21f645).


## 2026-11-03 — Observe billboard transition defect in user recording

Reviewed the supplied 28.234-second video and timestamped frames. Around 6 seconds
sumo switches to raccoon without a panel turn; near 24 seconds he switches back
during the outgoing rotation. The native six-second image timer acts immediately
and independently of the rotating geometry. A proper correction must retain one
selection through a complete visible turn and switch while hidden; the physical
rotation phase still needs tracing. This was read-only diagnosis, with no game
code/configuration changes or runtime launch. See
[the current feature guide](RACCOON-BILLBOARD.md) and
[video evidence (reference)](HISTORICAL-REFERENCES.md#ref-01c7f15002b9).

## Haze, coloured horizon and Lensflare restored — 2026-11-03

The native capability query omitted the blending flag required by the original
startup and Graphics Setup. That omission cleared Haze and Lensflare even when
the CFG had them ON. Advertise supported blending and the original Haze
navigation capability while retaining mode 8 and INI ownership of filtering/AA.
The existing native polygon path now displays the original coloured horizon;
level RGB values and original camera/altitude handling are preserved, including
the ability to use red or other colours rather than a fixed olive replacement.
The user's two current GFX1 choices were backed up and enabled, with no other
CFG changes. All 112 CTests pass; private Mission 4 captures show the gradient
and private menu checks verify both toggles and OK persistence. Individual flare
source/occlusion and red-region visual acceptance remain unverified. See the
[implementation and recovery guide](HAZE-LENSFLARE.md) and
[dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-a985d4017414). Earlier ledger entries
calling these rows unavailable describe the pre-restoration build.


## 2026-11-04 — Preserve final reconstructed menu and interface lettering

Saved the final heavy metallic menu A–Z version 3 and the nine-face interface
font pack version 2 in `assets/fonts/`, with editable complete archives, smaller
TTF archives, previews and SHA-256 checksums. The menu revision rounds B's lower
bowl and counter, gives J a distinct returning hook and preserves the earlier
N gap; the user kept the fuller B. The interface review corrected Kim/Maz
letterforms, added 12 symbols and refined font spacing and provenance labels.
The independent visual reviews, artifact validation and separate rebuilds are
documented in the [current font guide](FONT-RECONSTRUCTIONS.md) and the review
records inside each archive. This saves source material for later tasks; the
current game rendering and user settings were not changed.

## 2026-11-04 — Menu font source and atlas repairs

Corrected editable interface sources and installed their derived runtime pack. Shared metrics replace per-glyph bitmap stretching; overlapping V/W cells retain a blank guard strip. The briefing T is connected and lowercase i is lighter. See [implementation and bounded validation](FONT-RECONSTRUCTIONS.md#font-repairs--2026-11-04-third-pass-superseded-placement) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-9000b07fdb4c). Previous archives and runtime pack remain recoverable.

## 2026-11-04 — Uniform font strokes and display consistency

Interface v4 replaces per-glyph ink stretching with common strokes applied after centreline fitting. Shared punctuation artwork, variable mission-digit cells and guarded baseline placement repair the remaining gaps and raised d. Independent review and a multi-resolution display matrix are recorded in [the guide](FONT-RECONSTRUCTIONS.md#uniform-strokes-and-shared-texture-cells--2026-11-04-fourth-pass) and [evidence (reference)](HISTORICAL-REFERENCES.md#ref-268db6f0c53b). Previous packs remain recoverable.

## HUD source study and phosphor review — 2026-11-04

Extracted the original HUD resources with palettes, storage flags, resource locators and hashes, then prepared scalable clean/phosphor artwork and exact representative reticle/weapon-bar calls from bounded original-code traces. This is a review-only package: the user required approval before replacement, excluded the cockpit, and rejected the four target-symbol reconstructions. Those candidates were removed; the cockpit and symbols remain original. The game was not launched, rebuilt or changed. See the [source study, reconstruction choices and limits](HUD-PHOSPHOR-REVIEW-20261104.md) and [review page (text)](design-reviews/hud-phosphor-review-v1/Browse.txt).

Follow-up: smoothed only aradar02 (7107) with a source-bounded elliptical arc and regenerated its clean/phosphor exports. The original fill colour and anchors are preserved. Other candidate assets and original extracts were hash-checked unchanged; this is still awaiting review, with no runtime replacement.
