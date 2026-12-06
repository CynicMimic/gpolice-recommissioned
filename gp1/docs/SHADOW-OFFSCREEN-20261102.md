# Offscreen vehicle shadows — 2026-11-02

**Historical implementation checkpoint.** This report preserves the behaviour, limits, controls, hashes and tests of its named change. Later work supersedes some of those details; use [SHADOWS.md](SHADOWS.md) for the current implementation and [SHADOW-RECEIVERS-20261102.md](SHADOW-RECEIVERS-20261102.md) for the latest receiver evidence.

Vehicle visibility no longer determines whether a vehicle can contribute a
shadow. The native build retains live model membership independently of the
camera, refreshes unseen models' current world poses, and checks whether their
straight-down footprint can touch visible receiving geometry. Additional casters
stay within the currently selected draw distance. Hard edges, opacity 250, F4,
existing depth/layer behavior and the exact-output optimizations remain.

## Source and lifetime

The guarded integrator registers every original SHP model at constructor
47A2D8, after initialization, and removes it at destructor 47A2E4, before freeing
or reusing its address. This runs even with shadows disabled. It does not depend
on previously drawing a vehicle and does not retain a stale last-visible pose.
Generic owner chains exclude player-owned models and their nested components.
Only the established OEM vehicle catalogue is eligible; arbitrary scene models
are not promoted to casters.

Original resource handle tags ending in 1 contain the archive identity used by
47FA2C. Resident headers provide the same identity plus payload size and owner.
Both resolve the existing 1,588-location catalogue without loading or pinning an
unseen vehicle's resources. The source generator reproduces both the catalogue
and the unchanged source manifest. Cached identity is reconsidered when the
handle's location or payload size changes. Model destruction removes membership;
address reuse starts with an empty source cache.

Already drawn vehicles retain their exact captured render pose and are submitted
once. For the remaining registered vehicles, original 47A59C refreshes the model
with the original render tick at 53B8B8, exactly as 47A48C does before queue culling.
The guest-call wrapper preserves registers/flags/x87 state. Collection runs at
the existing world-complete seam, after receiving geometry is available and
before cockpit/HUD layers.

## Distance and footprint selection

Offscreen additions read the active world draw distance at 53DFF4 each frame;
there is no separately saved shadow-distance setting. Their model origins are
bounded by that distance from the current render camera in 3D, including detached
camera use. Visible original draws keep the game's own eligibility. Changes to
original graphics distance or native extended/atmosphere distance therefore
apply to extra shadow casters automatically.

Within range, transformed source bounds define a conservative XZ footprint.
The existing scene index checks that footprint against visible solid receivers
below the caster ceiling. A one-unit bound margin avoids rounding-edge exclusion.
Only candidates that can reach such geometry enter exact silhouette construction
and clipping. Camera angle or hull visibility is not a rejection condition.
Receiver ordering and exact clipping are unchanged. Large/index-overflow cases
retain the existing full-scan fallback.

The model registry follows allocated model lifetimes. The caster cache starts
at 256 entries and grows only if all current entries are occupied by contributing
casters, instead of dropping additional shadows at the former visible-only cap.
Unseen cache entries remain reusable. Registry storage is freed when the last
model is destroyed; caster allocations are freed on renderer detach. The 128
exact-pose shared cache remains bounded. No frame throttling, pose quantization,
outline simplification or extra collision probes are introduced.

## Validation

All 96 CTests pass. New checks cover a never-drawn/unloaded model, current moving
poses, resident/unloaded identity, duplicate draws, nested player ownership,
destruction, address reuse, a malformed owner cycle, registry growth and guarded
source-hook failure. A caster entirely behind a downward-facing camera still
produces its complete visible-ground shadow. Distance boundary and nonoverlap
checks reject it only for those reasons. 300 simultaneous eligible casters submit
without dropping the excess 44. The previous 612 exact geometry/opacity/order
comparisons and 60-frame replay still pass; the receiver broad phase additionally
must never reject any of their nonempty exact results. Registry and vehicle
ASan/UBSan tests pass, with leak checking disabled in the ptrace environment.

The final private 3200×2000 Intel MSAA2 flight uses copied saves/settings and
hardware-free silent audio. After loading completes, C at 21 seconds/F2 at 22 seconds enters the
established detached camera route, which moves forward and looks down over
traffic. F4 off/on captures show the effect disappearing and returning. Trace
samples record up to 3 additional casters that were not drawn that frame, and
all logged vehicle shadow frames have zero build failures/overflow. The 42-second
capture shows aircraft-shaped shadows on the road with the aircraft outside the
view. The earlier test routes stayed near the starting building and did not
exercise that specific case; they are not counted as offscreen visual proof.

Exact normal/candidate executable:
`534104acae04b275d06199a6ec6bfb159c1eca961adf4603960b436cf0cf4c3c`.
Evidence: `evidence/shadow-offscreen-20261102.json`; artifacts:
`local/shadow-offscreen-20261102/`. The targeted compositor aborted during forced
cleanup after completed captures (status -6); the earlier same-build `run-final`
ended with compositor status 0. All owned native/audio children and isolated
runtime directories were removed. These bounded runs do not establish normal
in-game exit. INI and CFG hashes match the prechange manifest; original assets
and user saves remain untouched.

## Remaining boundaries and rollback

The catalogue still describes original OEM geometry. Existing top-down first-hit
overhang limitations, zero-area projection onto perfectly vertical walls and
vehicle-hull receiver exclusions remain. Full-campaign/inactive-event model
behavior, every custom skin and Windows are not certified by this bounded run.
Performance remains scene-dependent; additional visible shadows necessarily add
work, with distance and receiver overlap checked before outline construction.
The earlier 65% CPU fixture result is not a new whole-game FPS measurement.

Rollback: restore `local/shadow-offscreen-20261102/baseline/gpolice-native` with
the game closed, keeping current INI/CFG/saves. Source baseline is 7d3d9bb.
The new registry and bounds code use portable C; only the existing pinned native
integration layer touches original guest addresses. Windows testing and installers
remain deferred. No retired Wine/DLL files or launchers are changed.
