# Video review and native city performance — 2026-11-02

The microphone was transcribed locally, separately from desktop/game audio.
The original video remains untouched. Timestamp intervals below are approximate
speech-recognition intervals, checked against the video frames.

| Video time | Instruction or observation | Development response |
| --- | --- | --- |
| 00:00–00:15 | Start Mission 1; keep the ship still and turn the camera. | Replaced the earlier moving/upward-facing test with a menu-only stationary city test. |
| 00:15–00:43 | Roughly 25–27 FPS ahead, roughly 150 looking up/down. | Profiled the dense city at the same 3200×2000 resolution, detail, distance and filtering. |
| 00:43–01:13 | Facade textures warp at screen edges; suspected widescreen interaction. | Fixed projected-vertex clipping in both indexed and linked texture paths. FOV is unchanged. |
| 01:13–end | Repeat the test without moving the ship. | Added camera-only left/right/up/down captures, with read-only position/orientation observations. |

Source and transcript identities are in
`evidence/native-video-review-20261102.json`. The local timestamped transcript is
`local/video-review-20261102-091639/mic.srt`.

## Findings and changes

The main textured-polygon callback accounted for about 65% of 32,000 samples of
the published guest entry. This sampling includes native work beneath that
callback; it is not a native instruction-pointer or self-time profile. Direct
CPU interval measurements then separated geometry, texture, material and GL
submission costs.

- Native texture lookup repeatedly scanned a 2,048-entry table. A bounded
  handle index removes those repeated scans while retaining revision and
  resource-ownership checks.
- Roughly 70% of adjacent city packets share exactly the same draw state.
  Gameplay now combines these packets, retaining primitive order, texture,
  blend/depth state, fog and visibility. About 7,500 logical packets become
  about 2,250 GPU draws. No geometry is removed or distance reduced.
- Geometry decoding performed separate checked reads for each index, U, V,
  projected XY and depth. It now reads contiguous arrays/records under the same
  bounds and lifetime checks. Four adjacent material mirror words are written
  as one checked block.
- Most faces have three or four vertices, but the decoder cleared and copied
  capacity for 256. Native output now copies only validated geometry spans;
  rejected packets still leave output unchanged.
- Original indexed/linked output clamped XY to the viewport without changing
  UV or reciprocal depth. The native GPU path retains projected XY and lets
  homogeneous clipping interpolate the texture coordinates correctly. This
  addresses edge squeezing without changing the chosen FOV.

A guest-memory reservation search experiment showed no demonstrated benefit;
there were only 15 reservations. It was reverted. System profiling permissions
were not weakened. The original scalar decoders remain available for exact
original-code comparisons.

## Controlled performance

These are private Intel Iris Xe/OpenGL runs of the native Linux executable,
with isolated silent audio and copied saves. The private compositor is test
infrastructure; normal play uses the direct SDL/OpenGL launcher. Numbers are
presented-frame interval rates, not a promise of the same desktop rate.

| Candidate | Stationary dense-city result |
| --- | --- |
| Previous build used in the recording | 34.4 FPS in the private reproduction |
| Texture index and initial clipping correction | 43.2–44.0 FPS |
| Checked geometry/material reads, batching disabled | About 49.7 FPS |
| Same binary, batching enabled | 67.2–70.2 FPS |
| Compact geometry copying, detailed timing enabled | 82.8–83.9 FPS in final settled intervals |
| Same final build, repeat with detailed timing disabled | 77.3–80.9 FPS |

All runs retain nearest filtering, AA off, AF off, 3200×2000, chosen FOV,
full detail, atmosphere distance and existing controls. Scene traffic and hover
bobbing vary naturally; the final observer checks horizontal position and
orientation. Early intro/light-view intervals are excluded from the city claim.
This is not a controlled comparison with the old Windows wrapper, and does not
establish the user's reported 120 FPS target as reached.

## Validation and boundaries

All 88 host tests pass. GPU API fixtures ran offscreen through Mesa software
rendering; separate private gameplay uses the Intel GPU. The batching fixture
compares complete RGB frames on/off and checks transparent order, texture
creation/update/release, readbacks, suppression, lines, bounded capacity, frame
boundaries and deferred GL error recovery. Clipping fixtures cover both source
families and both screen edges at 4:3 and 16:10, with analytic perspective UVs.
Sanitized original-code checks pass 8,192 indexed cases/146,216 vertices and
32,768 linked cases/105,298 ordered material events. The compact native decoder
also passes address/undefined-behavior sanitizer checks.

The final 166.8-second run delivered all 34 inputs, kept horizontal position
fixed during the camera turns, returned to the frontend and exited through
`ExitProcess(0)`. No crash log was produced; private display/audio processes
were cleaned up. The live executable matches the tested hash 25c4b0f4. Normal
INI, campaign save and original preferences hashes are unchanged. Full runtime
and preservation results are in `evidence/native-city-performance-20261102.json`
and DEVELOPMENT.md. Campaign progression remains the user's testing;
Windows is deferred. The previously identified original Graphics Options menu
availability gap is separate and is not represented as repaired by this work.

## Recovery and diagnostics

The earlier executable and unchanged INI are retained in
`local/perf-deep-20261102/baseline/`. With the game closed, that executable can
replace `build/gpolice-native` to roll back this performance/clipping change.
`GP_RENDER_BATCH=0` disables only batching for diagnosis. `GP_RENDER_PERF=1`
reports logical packets versus actual draws; `GP_ENGINE_PERF=1` adds coarse
per-call CPU timing. The latter reports engine passes, which can occur more
than once per presented frame. Neither diagnostic is enabled for normal play.
The normal save and preferences files are not used by private tests.
