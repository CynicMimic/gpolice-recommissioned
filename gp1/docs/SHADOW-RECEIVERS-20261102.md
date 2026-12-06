# Shadow receiver and occlusion correction — 2026-11-02

For the complete current implementation, data flow, configuration, source map and maintenance limits, read [SHADOWS.md](SHADOWS.md). This report preserves the evidence for the receiver correction.

The user's cone/traffic screenshots and visual observations establish the defect:
shadows can show through geometry, and vehicle receiving is inconsistent. This
change keeps the current CPU/GPU shadow path, hard opacity 250, straight-down
projection, selected draw distance and F4. It does not implement the separately
discussed GPU shadow-volume replacement.

## Corrections

The shadow decal previously used OpenGL polygon offset factor -1, units -4.
The slope factor can pull a grazing receiver shadow through nearer geometry.
It now uses factor 0, units -1, retaining the existing two-world-unit receiver
lift and depth testing. A new grazing-surface pixel regression fails with the
old factor and passes with the corrected factor. This is a confirmed mechanism,
not a claim to have reproduced the exact cone camera position.

The NPC collector previously excluded every catalogued vehicle hull, while the
player collector admitted other hulls. Both now capture opaque vehicle surfaces.
Faces and casters carry their vehicle owner. Model-parent chains collapse to the
first non-model entity, without following that entity to a shared world owner.
Only the casting vehicle and its attached parts are excluded. This applies to
visible and offscreen casters; no vehicle size threshold is used. The player
ceiling's former 256-unit self-exclusion gap is reduced to two units because
ownership now performs that exclusion. The live collection test and actual
vehicle submission test cover receiver inclusion and ownership.

Each shadow now clips away portions of lower receivers covered by higher
collected geometry below the caster. Exact convex polygon subtraction handles
partial roofs, stacked surfaces, inclined planes, height-ceiling intersections
and vehicle roofs without a raster mask. The existing spatial index limits
candidates; a one-world-unit plane tolerance avoids treating reconstruction
noise as a separate overlapping surface. Reusable bounded scratch storage holds
512 fragments of up to 16 vertices. Exceeding bounds omits that caster rather
than reverting to a mesh that leaks through geometry; trace mode reports failures.
Player refinement failure also discards the earlier pending mesh.

## Validation

All 97 CTests pass. New checks include small/large receivers, same-owner body
and attachments, moving receivers, partial/stacked roofs in either packet order,
slopes, caster height, index behavior and output bounds. Receiver ASan/UBSan
checks pass; leak checking is disabled in the established ptrace environment.

The GPU depth regression passes on Intel Iris Xe with exact MSAA2. A controlled
software OpenGL comparison fails with the old slope bias and passes with the
new bias. Existing near-black hard-edge and foreground hull depth checks pass.
The 612-case oracle still checks the underlying silhouette and unoccluded
clipping primitives; it is not an equivalence claim for deliberately corrected
stacked geometry. The 60-frame, 36-caster, 10,000-receiver flat-scene replay uses
the new first-hit path and retains identical output. Its measured CPU time was
1.320 ms/frame versus the historical unoptimized 3.504 ms/frame in this run;
this is not a matched comparison against the immediately preceding build or
a whole-game FPS improvement claim. Overlapping receivers necessarily add work.

The final private 3200x2000 Intel MSAA2 traffic flight completed hard-shadow and
F4 off/on captures using copied saves/settings and hardware-free silent audio.
No first-hit build/refinement failures or sampled caster overflows were logged.
The final compositor cleanup returned 0, the native child is gone, and owned
audio/runtime cleanup passed. The earlier candidate compositor aborted during
forced cleanup after captures; it is retained separately. Neither run establishes
normal in-game exit or exact reproduction of the supplied cone/vehicle views.

Final native executable SHA-256:
`e0cedbb76effc90fe057829dde734230abd097a95f0ff44445e281bf4d2a9582`.
Evidence: `evidence/shadow-receivers-20261102.json`; private artifacts and logs:
`local/shadow-receivers-20261102/`. Normal INI/CFG hashes are unchanged; user
saves and original media are untouched. Source baseline: `a510a44`.

## Remaining limits and rollback

The first-hit check sees submitted opaque solid geometry. It cannot block against
a roof face the original renderer never submits, including back-face/camera-culling
cases. Transparent/cutout surfaces remain outside the receiver path. Exact user
views, all vehicle overlaps, full campaign/custom assets and Windows remain open.
A complete light-space occluder representation would be a separate renderer change.

Restore `local/shadow-receivers-20261102/baseline/gpolice-native` with the game
closed, preserving current INI/CFG/saves. The normal native build is rebuilt for
the next launch. No retired Wine files, launcher, installer or remote is changed.
