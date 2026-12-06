# Exact-output shadow optimization — 2026-11-02

**Historical implementation checkpoint.** This report preserves the behaviour, limits, controls, hashes and tests of its named change. Later work supersedes some of those details; use [SHADOWS.md](SHADOWS.md) for the current implementation and [SHADOW-RECEIVERS-20261102.md](SHADOW-RECEIVERS-20261102.md) for the latest receiver evidence.

The native all-vehicle shadow path now avoids repeated receiver decoding,
whole-scene scans per caster, duplicate outline construction and an unused
player mask build. The ordinary `build/gpolice-native` is rebuilt. F4, hard
edges, opacity 250, straight-down projection, caster eligibility, receiver
planes and frame-by-frame pose updates retain their previous behavior.
User configuration and campaign data are preserved.

## Changes

- Decode each visible packet once for the player and scene collectors, retaining
  their independent filters, capacity, order and vehicle-hull eligibility. If
  cameras differ, use separate decoding. A failed player setup does not suppress
  the independent vehicle collector.
- Build an XZ spatial index once per collected scene. Queries retain original
  surface order and exact clipping; shared cells are deduplicated. Large faces
  remain globally eligible. Small scenes, oversized queries, allocation failure
  and entry-budget exhaustion use the original full scan. Late appends invalidate
  the index. The optional grid has 4,096 buckets and 131,072 entries (about 2.14 MiB).
- Share silhouettes only for identical source geometry, all nine exact Q14
  orientation values and scale. A 128-entry LRU pose cache complements the
  existing 256 component caches; each caster keeps its own output storage.
  Translation still uses the exact current origin. Changed poses rebuild without
  quantization or delayed updates. Pose storage is allocated as needed, bounded
  by 32 MiB worst case, and allocation failure simply rebuilds as before.
- Replace quadratic edge deduplication with exact-bit hashing, preserve edge
  order, and reject disjoint edge bounds before intersection calculations.
- Skip the coarse blurred probe mask when the player already has visible receiver
  planes. The collision fallback still builds the mask it requires.

No silhouette simplification, distance reduction, lower update rate, opacity
reduction or additional original collision probes are introduced.

## Validation and performance

All 95 CTests pass. The new test keeps frozen c2ecca2 receiver, silhouette and
vehicle implementations as independent comparison oracles. All 102 distinct
models across three poses and two height ceilings (612 cases) produce identical
silhouette pieces and receiver XYZ/alpha/order. Cases include negative cells,
shared seams, slopes, stacked heights, large faces, late appends and index-budget
exhaustion. A 60-frame replay with 36 moving casters, changing poses and 10,000
receiver triangles produces the same ordered output digest, with nonempty shadow
geometry every frame. Address/undefined-behavior sanitizer checks pass; leak
checking remains disabled for the tool's ptrace environment.

The deterministic replay measures **4.090 → 1.416 ms per frame**, a
**65.4% reduction** in measured shadow CPU work. It includes the former
two collectors versus shared collection, grid construction, vehicle caching and
clipping. Projection and drawing are unchanged and mocked in this fixture; this
is not a claim of 65.4% higher whole-game FPS. The busy-scene receiver
cost identified by the preceding private profile is the primary target. Actual
savings depend on traffic, pose changes and receiving geometry.

Private Intel OpenGL flight at 3200×2000 with copied MSAA2/AF4 settings, copied
saves and hardware-free silent audio completed ON/OFF/ON captures and logged both
F4 transitions. The final exact executable hash is
`db0a0a2a0af51d7509941caf0f3d824890388ca4e48708239d01d3ca17e15911`. The private compositor aborted during forced
cleanup after captures (`corrupted double-linked list`, status -6), as seen in
an earlier debug-key test; this run does not establish normal exit. The native
child is gone, all owned audio groups are gone, and the isolated runtime was
removed. The earlier instrumented optimization flight cleaned up with status 0.
Do not interpret the diagnostic compositor shutdown as a verified game crash.

Evidence: `evidence/shadow-optimization-20261102.json`; full private artifacts:
`local/shadow-opt-20261102/`. Normal INI/CFG hashes still match the prechange
manifest. Existing all-mission, custom-model, offscreen-caster, top-down first-hit
overhang and Windows limitations from VEHICLE-SHADOWS-20261102.md remain.

## Rollback and portability

Restore `local/shadow-opt-20261102/baseline/gpolice-native` to the ordinary build
path with the game closed; retain current INI and saves. Source baseline: c2ecca2.
The new algorithms use portable C with bounded storage and no platform renderer
API changes. Windows execution remains untested. No launcher, installer, source
assets or retired Wine/DLL installation is changed.
