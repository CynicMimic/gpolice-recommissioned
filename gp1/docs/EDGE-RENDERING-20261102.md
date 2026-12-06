# Screen-edge geometry and texture correction — 2026-11-02

**Naming update — 2026-11-07:** the application shortcut is now **G-Police: Recommissioned**.
Older G-Police Recomp references below describe their recorded checkpoint;
see [current project naming](PROJECT-NAME.md).

The user reported texture warping and apparent pop-in at screen edges in
`2026-11-02 10-48-25.mkv`. This pass fixes the native submission paths and adopts
the native Linux port as the sole development baseline. The later request also
enables real-time shadows, 2× MSAA and 4× AF; nearest texture sampling is retained.

## Supplied evidence

The 24.284-second, 3200×2000/60 FPS recording was copied locally and SHA-256
verified as `e2314f21e54ba0c56f5f6f32cbd8bb00dc4708c84b522a1d29cc1aad247fe602`.
Four contact sheets and full-size roof/dome frames were reviewed. The separate
microphone stream contains exact digital silence; the transcription output
“You” is a hallucination and supplies no instruction. Original video, contact
sheets, hashes and timed observations are indexed in
`evidence/native-edge-video-20261102.json`.

## Causes and implementation

Two native paths were still wrong despite the previous textured-decoder fix:

* Flat and Gouraud polygon callbacks, plus general polygon `49F330`, moved
  offscreen vertices onto the viewport boundary without updating their other
  attributes. This changes a polygon's shape and its interpolation as corners
  cross the edge. Their native GPU variants now retain the actual projected
  positions. OpenGL clips the resulting triangles with their vertex attributes.
  The exact OEM decoder APIs still reproduce the original clamp for the pinned
  original-code differential tests. The general two-point widened quad uses the
  same GPU correction; ordinary UI/sprite adapters are unchanged.
* The fully integrated material owner could select affine texture interpolation
  for 3D geometry. A live material trace recorded perspective state 4=0 and
  affine GPU materials, including reached roofs/facades with unequal reciprocal
  depths. The earlier pixel fixture supplied its material directly, so it had
  missed this live-owner behavior. Affine interpolation can shear a surface and
  change when edge clipping changes its triangle fan.

`gp_native_material_draw_projected` now selects perspective-correct UVs for the
three textured 3D submission families: linked world faces, indexed/shared world
variants and general `49F330`. It changes only the resolved GPU material's UV
interpolation policy. The original logical material tracker still records OEM
state 4 exactly, and ordinary `gp_native_material_draw` retains that state for
UI and sprite submissions. This is an explicit native 3D rendering choice,
not a claim that the OEM scene descriptor requested perspective correction.
Depth, blending, keying, fog, source texture pixels and resource ownership are
unchanged. No FOV, view distance, object culling, LOD or simulation setting was
changed to hide an edge problem.

The original scene path at `494A18/494ADB` can copy the descriptor's perspective
choice into `579610`; a zero here is not proof of an OpenGL capability fallback.
The native policy therefore belongs at the explicit projected draw boundary,
not in a global shader override or a fabricated original capability result.

## Upstream projection check

An additional read-only trace examined whether original `48B9EC` projection
had already damaged a boundary vertex before the native decoder. Merely seeing
`x=3199`, or a five-corner polygon, proves neither an incorrect clamp nor a
correct clipping intersection. The original routine writes projected XY while
UVs may have been interpolated by earlier clipping.

The reached texture in the first trace had GPU ID 131113 and OEM resource
handle 5337964; these identifiers are not interchangeable. A corrected bounded
trace captured one four-corner boundary packet. For its equal camera-X pair,
relative X=1514 at depth 3649 predicts X=1599.01 at depth 3455; the boundary vertex
actually has relative X=1599, or screen X=3199 with origin 1600. That sampled
corner is correctly projected within integer precision. No upstream sidecar,
viewport widening or speculative reprojection was introduced. This is bounded
source/runtime evidence, not proof about every campaign polygon.

## Verification

The complete native build passes 90/90 CTests. The expanded real-GL fixture feeds
indexed and linked source records through a complete live material owner with
OEM perspective state 0, then compares sampled edge pixels with analytic
perspective interpolation at both sides in 4:3 and 16:10. It also verifies that
the ordinary material adapter retains affine behavior and that the owner state
is unchanged. Flat/Gouraud coverage tests check actual edge geometry; the
`49F330` unit/live-adapter checks cover offscreen coordinates, UV/depth/RHW
preservation and the widened quad.

The unchanged OEM polygon oracle passes 24,576 cases / 603,614 vertices with
ASan/UBSan. The general `49F330` original geometry/material oracle passes 1,024
cases with sanitizers. All 13 pinned framework patches, configuration validation
and normal launcher path checks pass.

An intermediate no-AA/AF, shadows-off candidate completed a 166.9-second private
3200×2000 run with all 62 inputs, 17 captures, yaw/pitch sweeps, firing,
pause/resume, original ExitProcess(0) and complete owned-process cleanup. Its
captures were reviewed for geometry and world textures. This is a camera-sweep
comparison, not a pixel-identical replay of the user's location: traffic and
vertical hover vary, and the supplied clip does not encode a restorable position.

The final requested-profile run completed in 166.8 seconds with 67/67 inputs,
18 complete captures, camera sweeps, a detached downward view, firing,
pause/resume, frontend return and original ExitProcess(0). The log confirms
actual gameplay samples=2 and 999 matched enhanced-shadow mesh submissions.
All owned processes cleaned up and the original save/CFG hashes are unchanged.
Results are indexed in `evidence/native-edge-rendering-20261102.json`. Full campaign progression remains
user testing. Windows, broader hardware, Venom-shadow appearance and universal
visual parity are not certified by this bounded run. No new FPS gain is claimed:
this pass changes correctness and the user also enabled additional GPU work.

## Installed profile and rollback

Final binary SHA-256:
`c92f6aee65f48a4180c0da2bdcac71bc5cb82310c8ccdcc57c76d13998e25efe`.
Live INI and tracked starting template SHA-256:
`bb1996e8e36235e5901a8459ffa21b29e14195cc3c4e725280f4819e759486b0`.
The ordinary G-Police Recomp shortcut uses this binary and adjacent INI.

```ini
[Graphics]
ModernAA = msaa
MSAASamples = 2
Anisotropy = 4
TextureFilterMode = nearest

[Shadows]
Enabled = true
Opacity = 210
```

The pre-pass executable and INI are preserved in
`local/edge-fix-20261102/baseline/`; restoring those also restores the reported
rendering faults and the prior AA/AF/shadow preferences. Campaign saves and
original CFG are preserved independently. The current asset view uses 39
verified files owned by this port. Its former links are preserved under
`local/edge-fix-20261102/data-view-before-native-base/`. No retired-mod files,
original media or launcher were deleted or changed. See `NATIVE-BASELINE.md` for
the current feature matrix and `evidence/native-base-assets-20261102.json` for
all source-asset hashes.
