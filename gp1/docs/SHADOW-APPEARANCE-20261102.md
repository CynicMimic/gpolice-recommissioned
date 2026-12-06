# Native player-shadow overlap and appearance correction

**Historical implementation checkpoint.** This report preserves the behaviour, limits, controls, hashes and tests of its named change. Later work supersedes some of those details; use [SHADOWS.md](SHADOWS.md) for the current implementation and [SHADOW-RECEIVERS-20261102.md](SHADOW-RECEIVERS-20261102.md) for the latest receiver evidence.

Follow-up: `SHADOW-DEPTH-20261102.md` corrects world/ship depth ordering,
visible receiver alignment, projection seams and the requested tighter feather.
This report preserves the earlier suppression/darkness milestone.

The user reported that the enhanced shadow and original flat projection both
remained visible, and requested a much darker, exaggerated shadow with soft
edges. Their visual report is accepted; native source inspection confirmed a
deferred-draw suppression bug.

## Cause and correction

The previous adapter suppressed draw packets only while `48F6F8` enqueued the
original shadow. The queue consumed it later, after suppression ended. The
replacement already drew at world completion, so both could reach the screen.

Suppression now wraps the actual resolved shape draw `487988`: all seven lifted
copies each of `48FBBE` and `48FBDC`, and five direct copies of `4901C0`.
It matches player, shadow, source payload, transform and model identity against
the successfully prepared replacement. The complete original routine still
runs, preserving resource and material side effects; only its render submission
is omitted. Failed preparation retains the original fallback. A successful
empty or zero-opacity replacement suppresses the original too. Frame, phase,
world-completion and identity guards prevent stale replacement reuse.

Opacity increases from 210 to 250/255 in the native default, tracked template
and live profile. The native mask adapter maps Gaussian coverage through
smoothstep, reaching full core coverage at half the former coverage. This
strengthens the silhouette without eliminating its outer feather. Alpha now
interpolates between vertices, including near/far clip intersections, instead
of using one constant alpha per triangle. Roof/ground collision receivers,
height-discontinuity rejection, depth testing and disabled depth writes remain.

## Validation and exact build

Binary SHA-256:
`34a31f5652ab1e9b319c7b17567027dc0b46fd2c9895c32416b655986620f0e8`.
The normal launcher resolves this same tested binary. Live/template/candidate
INI SHA-256:
`b520726a55f108ccbb30bc452fd84dacec7e8d0991cb6b5302d7cdf71a79e86f`.

- Full optimized suite: 90/90 CTests. Direct/deferred draw suppression,
  unrelated-record rejection, empty replacement, failure fallback, clip alpha,
  both craft and roof/ground discontinuities are covered.
- ASan/UBSan: mesh, projection and live-scope tests pass, with leak detection
  disabled. Source integration remains guarded, atomic and idempotent.
- Separate OpenGL pixel fixture: 104 darkened pixels, zero brightened pixels,
  27 near-black core pixels and 61 soft-transition pixels; scene depth unchanged.
  This Xvfb/llvmpipe fixture passed without MSAA. Its 2-sample attempt was refused
  because the driver allocated 4; this is not a 2-sample fixture pass.
- Exact candidate completed 106.9 seconds of silent private Intel OpenGL
  X11/Xwayland gameplay at 3200×2000 with actual 2-sample MSAA, 42 successful
  input actions, eight complete captures, flight/free-camera views, pause/resume,
  frontend return and original `ExitProcess(0)`. It suppressed 1,346 original
  shape draws / 8,952 packets and submitted 1,346 replacement meshes. Its first
  measured footprint darkened 22,506 pixels, with none brightened. All owned
  game/display/audio processes cleaned up.

The downward roof capture at `local/shadow-fix-20261102/run2/run2-frame-32.png`
shows the denser soft silhouette. This is bounded evidence, not a claim of
user acceptance or exhaustive geometry coverage. The initial private copy
exited before gameplay because its sibling menu-art path was missing; adding
the isolated asset link fixed the setup for the completed run.

## Preservation and limits

Only the requested opacity changed in the live INI. User save and original CFG
hashes match the preflight copy. No retired Wine launcher/DLL, original asset,
or campaign progression was changed. Rollback binary and INI are retained in
`local/shadow-fix-20261102/baseline/build/`; restoring them also restores the
reported overlap and weaker shadow. Raw logs, copied saves, captures and the
tested candidate remain in `local/shadow-fix-20261102/`. Curated evidence is
`evidence/native-shadow-appearance-20261102.json`.

This remains a player-only collision-receiver shadow. Thin visual details and
unresolved roof transitions can still differ from rendered geometry. Live
Venom, other missions, general city/NPC shadows, controlled performance and
Windows are not established by this pass. The user's next visual check decides
whether this stronger appearance meets the requested style.
