# Individual debris shadows — 2026-11-03

Explosion pieces now select their own original polygon for shadow casting.
Previously they retained separate moving shadows, but every shadow used the
complete vehicle silhouette. The correction preserves straight-down GPU
projection, approximately 70% opacity, hard edges by default, experimental
softness, the F2/F3/F4 controls and the preceding offscreen orientation fix.
The current implementation guide is [SHADOWS.md](SHADOWS.md).

## Confirmed mechanism

The user's visual report establishes the defect. Original-code tracing shows
why the native path produced it: debris can retain the same SHP resource handle
as its parent vehicle. Its model field at offset `96` carries a polygon index,
with `FFFFFFFF` meaning the whole shape. Setter `47A390` writes this field;
debris setup at `423F85` calls it after assigning the original resource handle
and fragment pivot. Queue setup at `47A4DD` copies a non-default selector into
the input record and sets flag `8000`. Queue expansion at `48F973` moves that
selector to resolved-record offset `24`.

Queue dispatch `48FB2E` branches to the separate fragment renderer `48E6C4`.
At `48E9CF` it indexes the original SHP polygon table at offset `36` hexadecimal
(54 decimal), selecting just that polygon. The native registry instead
identified only the archive asset and supplied its complete mesh. Its ordinary
visible-draw hooks did not cover the separate fragment renderer either.

## Implementation and ownership

The [catalogue exporter](../scripts/export_vehicle_shadows.py) still checks
polygon corners against original edge topology. It now preserves each original
polygon's index and exports a compact mesh containing only that polygon's
vertices and triangle fan. The existing 102 distinct meshes and 1,588 archive
locations remain; there are 4,538 distinct-mesh polygon entries. Repeated archive
copies share those immutable arrays. Their union reproduces the existing 8,382
source triangles exactly, without modifying the owned original assets.

`gp_vehicle_source_select` returns the full mesh for `FFFFFFFF`, the corresponding
compact mesh for an in-range face index, or no mesh for an invalid selection.
The registry caches archive identity separately and reads the selector each
time, so a stable resource handle cannot freeze a piece's geometry. Compact
vertices also keep bounds and minimum height specific to the piece. GPU buffers
remain cached by immutable geometry and are created only when needed.

The original fragment renderer subtracts a local pivot before rotating its
corners. `47A59C` refreshes that pivot into transform offset `22`; the renderer
rounds it to unscaled SHP coordinates at `48EA81–48EB30` and subtracts it at
`48EC85–48ECA2`. The shared native helper reproduces the signed rounding and
applies the rotated, scaled subtraction to the submitted world origin. This
avoids rebuilding a mesh for every tumble. The existing integer origin rounds
by at most half a world unit per axis. Unreadable pivots, out-of-range raw
coordinates and overflowing adjusted positions omit the caster.

The fragment's receiving ceiling is its actual lowest transformed corner minus
the existing two-unit separation. Road vehicles retain their original contact
allowance, but debris must not use that allowance around its adjusted origin:
that point can be outside the selected polygon. Both CPU and GPU submission
therefore reject receiving surfaces above the piece itself.

The guarded [integrator](../scripts/integrate_native_shadows.py) adds draw scopes
around all seven lifted copies of `48FB35`. Visible fragments use the queued
selector and exact draw transform, and receive their own ownership scope.
Offscreen fragments use model offset `96` after the normal transform refresh.
Both paths call the same geometry/pivot helper and deduplicate by live model
identity. No original visibility flags, animation timing or resource-loading
decisions are changed by this repair. The CPU comparison path receives the same
selected mesh; GPU projection and filtering shaders are unchanged.

## Validation and limits

The completed executable has SHA-256
`788add4ef1c2c3c2a96819ffac7a5357e51891dcd6d61d1b79daeb4058b79581`.
It is installed at the normal native build path and matches the private test
candidate. Exact file hashes and results are in
[the evidence record (reference)](HISTORICAL-REFERENCES.md#ref-5373c336713d).

- All 104 CTests passed on the final implementation. The visible-fragment area
  oracle in `native-shadow-live` checks
  three queued Havoc polygons against independent polygon-area calculations and
  rejects an invalid selector without leaving a stale shadow.
- Catalogue tests compare every exported polygon corner/triangle with the
  corresponding full-mesh data. Registry tests cover all Havoc faces, changed
  selections under one resource identity, return to a whole hull, invalid
  indices, pivot rounding, scaled rotation, bad reads and overflow. Manager tests
  check the fragment's actual receiving ceiling. Existing
  destruction, address reuse and offscreen orientation checks still pass.
- The catalogue and manifest reproduce byte-for-byte from the owned assets;
  guarded integration is idempotent and rejects a changed fragment callsite.
  The caster test also passed address/undefined-behavior sanitizers with leak
  detection disabled.
- Six private Intel Iris Xe GPU image cases passed: hard and six-pixel feathered
  modes, each at 0/2/4 MSAA samples. A full/left/right/left/full sequence checks
  that the other piece's pixels become unshadowed and cached geometry cannot
  restore the full hull accidentally. A fragment below a roof must leave the
  roof entirely unshadowed, even when its adjusted origin is above the roof.
  Existing depth/occlusion tests also pass.
- An initial 85-second private 3200×2000 X11 gameplay smoke run reached the city and fired
  the cannon, with normal shadow collection and animation diagnostics. It did
  **not** produce an observed explosion or a debris diagnostic sample. It proves
  startup/gameplay compatibility only; live explosion appearance and all campaign
  vehicle types still need visual acceptance. All owned game/compositor/audio
  processes were cleaned up. Normal INI and eleven save/profile files retained
  their hashes.
- A second 65-second private run tested the final build and exercised actual
  debris through the original fragment draw path. Its bounded trace has 68
  samples across 19 model addresses: 32 samples use a triangle and 36 use a
  quadrilateral represented by two triangles. None use a full vehicle mesh.
  All sampled paths are `draw`; unseen debris remains covered by component
  tests rather than this runtime trace. Captures show gameplay and flying pieces,
  but do not establish full temporal visual acceptance of every shadow. The
  final candidate matches the normal executable, and process/audio cleanup and
  normal-file preservation passed again.

No rendering-cost benchmark was run. Softness remains experimental/debug only.
An intermediate manager-test run failed because the newly added fragment case
increased the submission count while a later assertion still expected the old
count. Correcting that test expectation produced the final clean 104-test run;
the failed log is retained as `ctest-final.log`, and the passing run as
`ctest-complete.log` in the raw evidence directory.

Existing receiver-visibility, unsupported custom-model and Windows limitations
still apply. `[shadow-debris]` diagnostics under `GP_SHADOW_TRACE=1` identify
the fragment face, compact vertex/triangle counts and collection path; they are
bounded samples, not an exhaustive frame log.

Raw evidence and the preceding source/binary snapshot are under
`local/shadow-debris-20261103/`. The saved baseline executable is a reversible
runtime rollback. For a source rollback, restore only the affected shadow files
from that snapshot and regenerate through the guarded integrator; preserve the
separate offscreen orientation work and unrelated current repository changes.
