# Native shadow depth, surface receivers and tighter feather — 2026-11-02

**Historical implementation checkpoint.** This report preserves the behaviour, limits, controls, hashes and tests of its named change. Later work supersedes some of those details; use [SHADOWS.md](SHADOWS.md) for the current implementation and [SHADOW-RECEIVERS-20261102.md](SHADOW-RECEIVERS-20261102.md) for the latest receiver evidence.

The user's screenshots establish shadow-over-ship, building-over-ship and
view-dependent fine lines in close views. Their visual report is the starting
evidence. This pass corrects the native renderer's depth contract, then aligns
the player shadow with rendered receiving geometry and halves the blur sigma.

## Rendering correction

Most sampled original world materials had depth testing disabled while their
logical depth-write bit was set. OpenGL does not write depth with its depth
test disabled. Thus a depth-tested shadow did not have a complete world/ship
depth buffer to test against; original painter order also allowed later building
packets to cover nearer aircraft.

Native projected world draws now test depth. Opaque and keyed opaque draws write
it; blended effects test without writing. The existing world-completion seam
ends this policy before the cockpit and HUD. Cockpit geometry remains an overlay.
Source material tracking and frontend behavior are preserved. This applies even
when enhanced shadows are disabled.

A second issue was that OEM projected depth is model-scaled. `487B7A..487C6D`
computes the effective transform scale and translated model depth. Original
`496CAA` reads the active transform at `53E018+4A`; queued draws restore that
transform, whereas `53E068` can describe a different, later shape. GPU polygon
adapters now convert depth by `effective_scale / 4096` into common world/16
units. Original clipping validity is checked before this conversion; normalized
near-depth is clamped afterward. Reference decoders retain their earlier output.

## Visible receiving surfaces

Once depth worked, the sampled collision roof lay about 512 source world units
below the visible roof reconstructed from depth. This is a measured mismatch,
not proof that all collision geometry has a fixed offset. Simply disabling
shadow depth would reintroduce the reported self-overlap.

The native pass now retains up to 4,096 nearby solid, upward-facing rendered
triangles. It reconstructs them from submitted XY/RHW and the actual inverse
camera matrix, then clips the silhouette mask cells directly against those triangles.
The existing scene depth selects the visible receiver where surfaces overlap.
The receiver ceiling is the lowest rotated source aircraft vertex minus a
256-unit quantization margin. This excludes the player body. Blended and genuinely
keyed cutout surfaces are not collected; an enabled key state on a non-keyed
texture does not make a solid roof ineligible. Collision receivers remain the
fallback outside collected surfaces or if capacity is exhausted. No allocation
occurs per draw, and fan triangles reuse vertex unprojections.

At world completion, the successfully staged shadow is refined on those visible
surfaces before submission. Every nonempty mask cell is clipped to each intersecting
receiver triangle and the caster ceiling, with shared alpha sampling and a
2-unit surface lift. This follows roof boundaries without dropping an entire
sampled cell across a step. The direct clipping fixture accounts for the full
receiver area, including every triangle/grid join. It has the same bounded
4,096-output-triangle capacity; failure retains the already staged collision
replacement. The old direct/deferred flat-shadow suppression and initial
preparation-failure fallback remain in place.

Intermediate builds re-sampled the visible planes, but even increased tolerance
left dropped cells. Direct clipping supersedes that experiment; the ordinary
collision fallback retains its original 4-unit tolerance and 2-unit lift.

Shadow projection now preserves continuous camera coordinates and subpixel XY.
It no longer rounds each vertex independently to Q4/whole pixels, which opened
T-junction seams. A shadow-only slope-scaled polygon offset (-1, -4 depth units)
handles residual coplanar precision without changing world depth or source state.
It is included in material/batch equality and is disabled for subsequent ordinary
draws. Shadows still test depth and never write it.

## Appearance

Opacity remains 250/255 with the previous dense-core tone curve. The native mask
uses a three-tap binomial kernel [64,128,64] instead of the historical nine-tap
[1,8,28,56,70,56,28,8,1], both normalized to 256. Variance changes from 2 to 0.5,
so blur standard deviation is exactly halved. The old mask entry point retains
its nine-tap result; only the native style selects the new kernel. Discrete edge
pixel counts need not halve exactly.

## Validation and preservation

Current binary SHA-256:
`29e28a77a27b128257595a7f63edff069f8674bc425a2fb4979e4f5d049cca6b`.
The ordinary native launcher uses this build. Live/template INI remains
`b520726a55f108ccbb30bc452fd84dacec7e8d0991cb6b5302d7cdf71a79e86f`:
shadows enabled at 250, exact 2x MSAA, AF4 and nearest texture sampling.

The exact final build passes 92/92 CTests. Focused receiver, mesh, projection,
live-scope, collision and layer checks also pass. Tests cover cross-model depth scale,
GPU/reference separation, cockpit policy, transparent depth writes, inverse
scaled-camera reconstruction, highest receiver, slope, caster exclusion,
capacity failure, complete clipped area and preservation of real height discontinuities.

The separate OpenGL pixel fixture confirms the nearer ship proxy remains visible
at every pixel when a building and shadow are submitted afterward, with unchanged
scene depth. At zero MSAA on private llvmpipe, it measured 38 near-black core
pixels and 48 feather pixels, versus 27/61 in the prior appearance fixture.
Sanitized mesh, projection, lifecycle and receiver fixtures pass with leak
detection disabled. The actual game check uses Intel OpenGL and exact two-sample
MSAA, separately from this zero-sample fixture.

Private runs 6 and 7 each completed 46 actions, eight captures, detached camera
sweeps, pause/resume, frontend return and original ExitProcess(0) in about 107
seconds. Run 7's first measured shadow footprint darkened 137,503 pixels and
brightened none. Run 9 tests the exact direct-clipping build in the downward
roof view for 37 seconds: 145,459 pixels darkened, none brightened, and 1,257
shadow triangles clipped against 107 retained receiver triangles in its first
measured footprint. This diagnostic ended by bounded cleanup, not normal exit.
Its details and all hashes are indexed in
`evidence/native-shadow-depth-20261102.json`.

User save, original CFG and both INIs match the preflight hashes. No source media,
Wine files, normal launcher scripts or campaign progress were modified. All
private runs use copied saves, an offscreen display and hardware-free silent
audio, with owned-process cleanup. Baseline binaries/configuration and both
supplied screenshots are preserved under `local/shadow-depth-20261102/`.
Restore `baseline/build/gpolice-native` there to undo the renderer change; it also
restores the reported artifacts. Failed intermediate runs are retained as
engineering evidence rather than counted as passes.

## Limits

The supplied screenshot viewpoint has not been reproduced exactly, so user verification
of the close ship/building angles remains the final appearance check. The pixel
fixture proves ordering with controlled geometry, not every live aircraft mesh.
This is still a player-only sampled receiver effect, not general city shadow
mapping. Tiny geometry between probes, truly keyed cutouts, moving receivers,
other missions, live Venom and Windows need separate checks. Extra surface
collection and refinement have a cost; these camera runs are not a controlled
performance comparison and do not establish a frame-rate guarantee.
