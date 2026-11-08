# Native world distance and original mesh detail

## Distance update — 2026-11-07

The native OpenGL world pass now applies [player-centred radial distance](PLAYER-DISTANCE-20261107.md)
to these selected ranges. Original camera arguments still bound submission,
but visible world fading and the new haze horizon share raw world radii.

`src/world_options.c` implements the user's C041/C044–C051 algorithms as native
C. `scripts/integrate_world_options.py` joins them to the exact OEM source lift.
There are no Windows hooks, executable-code writes, foreign pointer truncations,
global depth-test changes, full-screen fog, forced opaque materials or substitute
geometry. The module retains the original candidate consumers, clipping,
materials, scene order and simulation. The native module is integrated. The bounded Mission 2 check below verifies activity and reviewed views; it is **not a full-campaign or complete visual-parity pass**.

## Configuration and original settings

Call `gp_world_options_configure()` after host/snapshot memory initialization and
before original startup. It validates the entire input before changing settings;
NULL restores original selection. Invalid input returns false. The module owns
two 32 KiB guest-addressable candidate lists and one 256-byte civilian index
table, allocated once when an extended mode is configured.

```c
GPWorldOptions chosen = {
    .draw_mode = GP_WORLD_ATMOSPHERE,
    .draw_percent = 100,
    .draw_units = 8388608,
    .atmosphere_scale = 1,
    .extend_civilian_range = 1,
    .full_detail = 1,
};
if (!gp_world_options_configure(&chosen)) { /* report invalid config */ }
```

Modes are `GP_WORLD_ORIGINAL`, `GP_WORLD_PERCENT`, `GP_WORLD_UNLIMITED` and
`GP_WORLD_ATMOSPHERE`. Preserved legacy bounds are percentage100–400,
units1048576–8388608 and atmosphere scale0–100. “Unlimited” is the original
mod's finite configurable distance, not infinite rendering. Full detail is
independent of distance mode. Hor+ and numpad FOV belong to the camera module.

The original ViewDepth selector matters. At `46A024`, original camera setup
reads active selector byte`504FDE` and uses the table at`469EF0`. Value4 is
`V_FAR`, which selects the original175000 fade /195000 cull inputs at`469F30`.
The extended camera helper acts only on that combination and supported
640–8192 display dimensions. It runs at`469F62` **after** the original shared
simulation-distance store, changing only the renderer's camera arguments.
Lower original ViewDepth presets intentionally retain original behavior.

The accepted Stage1/2 native save overlay was created with software
`GFX1_ViewDepth=MID`. The prior restoration's selected Hardware1 profile is
`GFX2_ViewDepth=V_FAR`. Simply loading the mod INI does not migrate this original
setting. A versioned one-time settings migration must map the selected source
profile into the native renderer's active profile (currently `GFX1` for the
software reference), preserve its previous CFG and later native menu edits,
and retain separate source Hardware2 settings. Do not force`504FDE` each frame.
Private probes may use a copied CFG with`GFX1_ViewDepth=V_FAR`; this does not
prove that the persistent user profile migration was completed.

## Implemented original seams

| Behavior | Native implementation and retained boundary |
|---|---|
| Full original detail | At`476B5A`, select the existing near25-vertex ground mesh; at`48FB3F`, stop following the existing Shape+4E LOD link. No new car detail, texture fallback change or material change. |
| Atmosphere endpoints | Original black fade plus separate cull gap. Scale0:175000 fade,195000 black,215000 cull. Scale1:248352 fade,276736 black,296736 cull. Scale100 cull8388608. |
| Native fade eligibility | Four original Q14 face-fade fraction paths; translate the world gap into each current projected depth domain. All original face/material eligibility remains. |
| Wide arithmetic | Signed64 products/divisions for far/fade projection, frustum dimensions, render-object transform, far-depth ratios and ground midpoint projection. Preserve original rounding and signed16 clipping representation. |
| Terrain candidates | Enumerate only the loaded current region's valid cells, at most64×64. Deterministic far-to-near Manhattan-cell order retains contained-column visibility dependencies without a depth-buffer override. |
| Terrain vertices | Use the original289-vertex17×17 grid and native recursive midpoint rounding. No larger original mesh caches or resource lists. |
| Dome | World-anchored complete wall/roof candidate lists, inward-facing tests, native mesh submission and material handling. Scope seven render globals and restore all seven afterward. C051 retains the selected camera range for the dome. |
| Terrain/dome order | Interior camera retains original border→dome→interior passes. Only the original exterior-pass case merges valid cells into the sorted pass. |
| Civilian visibility | Only three original distance reads and bounded native byte permutation table change. Search radius stays≤127/width≤255 with255 sentinel; search distance≤2082151. Retention follows selected far distance. Population caps,30 search attempts, models and forward-cone test remain original. |

The civilian table remains stable across a temporary camera fallback while an
existing grid can still retain its width. The distance reads return to the
original value when extension is inactive. Original configuration uses the
original table and radius cap14. No mission/AI shared distance is overwritten.

## Source integration and coverage limit

The integrator requires original executable SHA-256
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.
It recreates complete original instruction expansions with the pinned lifter,
validates all generated aliases, checks headers, and plans all changes before
writing. A second apply writes nothing. Partial/edited integrations, missing
aliases and changed binaries fail without modifying any file.

There are39 integrated seams,119 generated copies across11 C files, plus one
explicitly absent original ratio seam: `48DAC4..48DADE`. Original disassembly
places that block in the geometry preparation routine beginning`48D880`;
the current lift has no corresponding body. It has **not** been classified
as software-only or proven unreachable. The report records `absent_from_lift`;
a future appearance must update/review its expected copy count before applying.
This remains a renderer/callgraph coverage question, not a passed feature.
An additional read-only original scan found no absolute pointer to`48D880` in
the full executable and no direct CALL/JMP to it in a linear executable-section
disassembly. That supports the possibility of unused original code, but does
not exclude a computed indirect target and is not an unreachability proof.

## Verification and remaining gameplay evidence

The isolated C test exercises range endpoints and invalid configuration,
original selection, camera gates, Q14 fade boundaries, wide signed arithmetic,
traffic byte limits,4096-cell uniqueness and order, negative world coordinates,
all grid vertices, clipping sentinels, dome bounds and scoped restoration.
Seven Python tests cover guarded integration, alias coverage, atomic failure,
read-only check mode, idempotence and explicit missing-path handling.

`tests/world_options_differential.py` compares17 native arithmetic seams with
their actual original lifted blocks over34000 deterministic cases. Original
mode checks registers and flags; extended mode checks representable arithmetic
register results and affected memory, excluding IDIV's undefined flags.
Expanded-range tests separately cover overflow cases where original32-bit
arithmetic intentionally differs.

The11 integrated C translation units compiled in a private copy of the
generated tree. The adapter test passes AddressSanitizer/UBSan; unaligned guest
access checks are disabled because the original packed ABI intentionally uses
unaligned fields. LeakSanitizer cannot run under the current sandbox's ptrace
environment, so leak checking was disabled for that run.

`gp_world_options_diagnostics()` exposes actual camera selections, active range
flags, enabled detail decisions reached, tile/grid/dome frame counts, fade calls,
fallbacks, invalid divisors, saturation and overflow counters. Counters are
cumulative. A requested INI value alone is insufficient evidence: a Mission2
probe should see selector4, selected range296736/248352, actual detail decisions,
and tile/grid/dome/fade activity, with no unexpected invalid/saturation counts.

Remaining acceptance requires flight with the migrated profile, approaching and
crossing a warp gate, interior/exterior dome views across headings and pitch,
far-object/terrain overlap, moving civilian traffic and the selected FOV range.
Capture the resulting native image and diagnostic counters. Test return to
original mode separately, then broaden campaign paths using
`CAMPAIGN-COMPATIBILITY.md`. None of the isolated tests proves visual parity,
stable frame rate, mission objectives or campaign completion.

## Portability notes

The arithmetic uses fixed-width integers, bounded storage, explicit division
rounding and guest-address conversion. It uses no x86 inline assembly, DLL
detours or Windows APIs. A future Windows build should preserve signed
division/remainder, floor-shift helpers, unaligned original field access and
32-bit guest versus native pointer separation. No Windows execution was tested.

## Integrated Mission 2 check — 2026-11-01

The native build loaded a private copy of the user's completed Mission 1 save
through the ordinary Load Mission flow. The installation migration upgraded the
unchanged software reference defaults for filtering, traffic, ViewDepth and
animated textures; it retained render resolution and preserved the pre-migration
CFG. Original files and the user's actual campaign save were unchanged.

A46-second private silent-sink run reached Mission2 flight, used F8 movement and
mouse look, F9 HUD toggling, cockpit return, keypad90-degree FOV and pause/resume.
Read-only object/event layout plus stable original selector1 identify Mission2
in143 samples. The original active ViewDepth is4. Native diagnostics confirm
atmosphere/civilian extension, far296736, fade248352, black276736,36 terrain cells,
542 tile/dome frames,5110 grid frames and167535 enabled detail decisions by the
last ten-second sample. Fallback/clamp/overflow/invalid-divisor/saturation and
invalid-atmosphere counters remain zero in this run. Reviewed captures show the
visible dome, buildings, streets, cockpit and HUD without the earlier fullscreen
clipping. Audio contains3321046 nonzero samples on a verified hardware-free sink.
The bounded run ended alive and paused, with no objectives completed.

See `evidence/world-options-stage3.json`. Other regions, outer dome boundaries,
extreme distances, later missions and native GPU material parity still require
separate tests. The launcher will migrate the user's native CFG on its next
normal launch; this test migrated only a private copy. It never forces the
original ViewDepth selector each frame.
