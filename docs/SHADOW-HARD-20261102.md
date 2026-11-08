# Hard downward shadows, continuous silhouette and F10 — 2026-11-02

**Historical implementation checkpoint.** This report preserves the behaviour, limits, controls, hashes and tests of its named change. Later work supersedes some of those details; use [SHADOWS.md](SHADOWS.md) for the current implementation and [SHADOW-RECEIVERS-20261102.md](SHADOW-RECEIVERS-20261102.md) for the latest receiver evidence.

The native Linux player shadow uses a continuous outline derived from the
original aircraft mesh. The user reported obvious pixelation after removing
blur from the coarse65×65 mask; that intermediate version is superseded.
The current outline has hard edges and opacity250/255, without a visible mask
resolution. Ordinary MSAA still antialiases geometric edges.

**F10** toggles player shadows off/on during focused, unpaused flight, including
F8 free camera. This is a session-only debug control: it writes no INI or campaign
setting. Restart restores the saved Shadows setting. Holding F10 does not repeat;
keys held across menus, focus or input-generation changes require release.
The current keyboard profile and camera tools do not use F10. Off suppresses both
the enhanced pass and the original flat player shadow. Exact payload, transform,
model and player guards protect unrelated geometry. Off skips mesh preparation
and receiver collection while preserving original game-side execution. F10 can
also temporarily enable the enhancement if its INI setting is disabled.

## Silhouette and receivers

`silhouette.c` projects the source triangles vertically into XZ, splits a planar
sweep at source vertices and edge intersections, and unions their intervals.
It merges unchanged boundary lines across bands into nonoverlapping trapezoids.
There is no raster outline, Gaussian blur or interpolated alpha feather. The
union avoids cumulative darkening where source faces overlap. Continuous
coordinates are rounded only when converted to the existing integer world-vertex
format. Source yaw/pitch/bank remain represented. Translation reuses the union;
a changed craft/basis rebuilds it. Both craft and several poses are checked
against independent source-triangle point coverage, including duplicate faces,
reversed winding, intersections and holes between disconnected portions.

Receiver triangles are clipped directly against these pieces and the caster
ceiling, with constant opacity and the existing depth-tested surface offset.
Already captured solid geometry is used for initial preparation when available,
avoiding redundant collision probes. Refinement at world completion includes
later receivers. When visible geometry is unavailable or preparation fails,
the collision path remains: its historical blurred coarse mask selects probes
only, and the resulting planes are clipped to the continuous silhouette.
The old mask and half-soft entry points remain unchanged for reference/future use.
A successful replacement owns the original shadow; initial preparation failure
still retains the original fallback. All geometry/sweep allocations are bounded
and owned, with no per-face allocations. Output capacity remains4096 triangles.

**Projection stays exactly downward**, as requested. The previous rendered-face
rule rejected slopes over60 degrees from horizontal. It now admits nonvertical
faces with `abs(normal.y) >= length * 0.0001`. Roofs, ramps, bevels and steep
inclined faces follow their actual planes and boundaries. Fixtures check an
80.5-degree face, caster exclusion, capacity failure and zero-area vertical walls.

A perfectly vertical wall is parallel to downward rays and has zero area in XZ.
Painting a silhouette down that wall would require a separate wrapping effect;
no angled light or artificial wrapping was introduced. The footprint passes
across vertical edges to lower eligible surfaces. Blended/keyed cutout faces
remain excluded; the collision fallback retains its conservative slope rule.
This is still a player effect, not city-wide shadow mapping. Camera depth selects
visible receivers, but there is no separate top-down first-hit depth map; stacked
overhangs and lower faces visible beneath roofs remain a receiver-occlusion limit.

## Validation and preservation

Final binary SHA-256:
`5a459feabefecc738f9e0cdd7bf044ed8371c8c101c7564a6ff14473e64f7b68`.
The normal native launcher uses this build after restart. Both INIs, the user's
save and original CFG retain their preflight hashes. No source media, Wine files,
launcher or campaign progress was changed.

The93-test suite and focused checks cover exact nonoverlapping union coverage,
Havoc/Venom, pose changes, cached translation versus fresh preparation, constant
opacity0/1/80/250/255, hard projected alpha through clipping, steep/vertical
receivers, no-probe visible preparation and F10 lifecycle/identity protection.
ASan/UBSan silhouette and mesh checks pass with leak detection disabled.
The no-MSAA GPU fixture measures56 deep pixels and zero intermediate feather,
unchanged scene depth, and every nearer ship-proxy pixel remains in front of
later building/shadow draws.

Private runs use Intel OpenGL with actual MSAA2, copied saves, offscreen
presentation and hardware-free silent audio. Run1 records the rejected coarse
hard mask; run2 demonstrates the continuous outline, but redundant collision
work was expensive. Run3 checks the final visible-first preparation. Each run
has15 actions and captures at28/32/35 seconds for ON/OFF/ON. The first F10 press
is held for one second to check it does not repeat. These are bounded36-second
diagnostics ended through owned cleanup, not normal menu exit or campaign tests.
Run3 retained188 receiver triangles and emitted191 shadow triangles in its first
sample. Preparation/submission stayed at122 while off, with original suppression
continuing. After resuming, preparation reached344 with86ms cumulative measured
build time and zero collision probes in this view. This is a scoped preparation
counter, not a controlled full-frame performance comparison.
Final counters, capture hashes and test logs are indexed in
`evidence/native-shadow-hard-20261102.json`.

The captures establish this roof-view outline and toggle. Exact user close
angles, live steep-face crossings, broader missions, live Venom, overhang
occlusion, controlled performance and Windows remain acceptance limits.
User visual checks remain the appearance acceptance evidence.

Rollback executable/INI: `local/shadow-hard-20261102/baseline/`. Intermediate
binaries, logs and screenshots remain under the same experiment directory.
Restoring its baseline executable reverts this task. Earlier dated reports
retain their historical softer-shadow identities and measurements.
