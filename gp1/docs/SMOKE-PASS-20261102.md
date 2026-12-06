# Native single-sample smoke experiment — 2026-11-02

## Result and operating status

The requested full-resolution single-sample smoke path is implemented in the
native Linux renderer. It composites each consecutive smoke group at its original
position in the draw stream, before the next world surface, other effect, cockpit
or HUD draw. It supports AA off, exact 2× and 4× MSAA, and SMAA. It does not reduce
resolution, filtering, fog, draw distance, source texture detail or particle count.

**The experiment is disabled by default.** Complete-frame GPU measurements on
this machine's Intel Iris Xe show a regression, including the copies, edge
preservation and final AA work. There is no demonstrated end-frame-rate gain.
The previous normal executable remains installed. A separately frozen candidate
is retained under `local/smoke-pass-20261102/final-candidate/`; rebuilding the
current sources also leaves this feature off unless explicitly requested through
the developer environment switch. This decision follows the user's priority of
final frame rate while retaining image quality.

Set `GP_RENDER_SMOKE=1` before opening a renderer context to test it. Omission,
`0`, and all other values use the existing ordered renderer. This is a developer
comparison switch, not an INI setting or a recommended user configuration.
Changing it during an open context is unsupported; restart the process. Optional
`GP_SMOKE_TRACE=1` logs the first 64 routed groups, including command count, first
blend/depth state and sample count. `GP_EFFECT_TRACE=1` identifies recognised
texture uploads. No settings or saves are changed by either diagnostic.

## Identifying diffuse smoke

Source texture names are not stable GPU handles: the original resource manager
can alias, reload and reuse addresses. The catalogue script reads the owned OEM
archives and identifies the 26 named images `flsmk1..6`, `blsmk1..6`, `rdsmk1..6`
and `rsteam0..7`. Their original shape references identify smoke and steam.
The first eighteen are 16×16 pixels; steam is 64×64. The generated
[asset evidence (reference)](HISTORICAL-REFERENCES.md#ref-2aa5e7aacb09) records source archive
SHA-256 values and each decoded image's SHA-256 and 64-bit FNV fingerprint.
No source artwork is embedded in the tracked header or evidence.

`engine_texture.c` decodes the existing TEX/PAL/BMP resources as before. On upload,
`smoke_catalog.h` checks candidate dimensions and the complete RGBA fingerprint,
then tags the owned GPU texture through `gp_render_texture_diffuse_smoke`.
This fingerprint is an identification aid, not a cryptographic identity proof.
Changed replacement art remains unclassified. Updating GPU pixels revokes the
tag; a new upload is classified afresh, and handle generations prevent stale
handles from referring to reused slots. Classification changes flush pending
draws before changing ownership metadata.

Only tagged gameplay triangles with blending, no depth writes and no decal bias
qualify. Other textures, opaque geometry, lines, frontend draws, sparks and
unrecognised effects remain on the original path. A diffuse-looking effect with
another source image is not automatically included. The private gameplay trace
in this investigation exercised weapon impacts but registered none of these 26
images; actual campaign smoke routing remains unverified by that trace.

## Ordered rendering and image preservation

`native_render.c` retains its existing adjacent batching and ordered command
stream. While draining that stream, it finds a consecutive run of eligible draws.
It renders and composites that run immediately, then resumes the following
original command. Different smoke textures and blend modes may share a run,
but are drawn in their original order with their original material and fog.
Capacity flushes, readbacks and texture mutations end the current run naturally.
The direct submission route uses the same operation for one command.

The implementation is in `src/render/smoke_pass.inc`. It calculates a conservative
screen rectangle around the submitted triangles, clipped to the gameplay
viewport. A full drawable-size RGB8 colour texture and depth24/stencil8 buffer
are allocated lazily and reused. Only the bounded rectangle is copied and
composited. Full resolution means one pixel per drawable pixel, not half-size
smoke. Resizing recreates the attachments; closing the GL context releases them,
the auxiliary mask, shaders, vertex buffer and CPU edge storage.

The single-sample layer starts with the current scene colour and depth. Original
smoke draws then blend into that background. Seeding the layer preserves the
existing RGB8 rounding and saturation after every layer, including mixed alpha
and additive blending. Accumulating transparent colour against black and applying
one final blend would not preserve those intermediate operations in general.
With AA off or SMAA, the resulting colour rectangle is copied back immediately.
SMAA still runs once at the normal end-of-frame boundary.

MSAA stores separate coverage samples for a pixel. Resolving the scene into a
single layer and copying it back indiscriminately would erase earlier sample
edges and could change depth intersections. For the opt-in path, the main MSAA
colour and depth attachments are sampleable multisample textures with the same
RGB8/depth24-stencil8 formats. Their allocated sample count is checked exactly.
The ordinary disabled path retains its original renderbuffer attachments.

An R8 mask marks any pixel whose existing scene samples disagree in colour or
depth. It also includes conservative two-physical-pixel strips around every smoke
triangle edge. A depth shader marks intersections of sloped smoke with scene
depth, using depth derivatives plus two depth24 precision steps. Constant-depth
commands skip that last draw. This intentionally overestimates where sample
coverage might matter.

The mask is transferred into stencil for early rejection. Interior pixels use
the single-sample smoke result; marked pixels keep the original scene and replay
the original smoke draws on the MSAA target. These regions are disjoint, so
smoke is not blended twice. Original shader transforms, blending, texture
filtering, cutouts and depth tests are reused. The helper restores the main
framebuffer, viewport, program, vertex array, active texture unit and disabled
stencil/scissor state before the next ordered command. Shadow passes initialise
their stencil region themselves; they do not depend on retained smoke stencil.

If optional layer/mask/shader preparation fails before scene pixels are changed,
the helper logs the failure and uses original ordered draws until context reopen.
A draw/composite error after preparation follows the existing renderer error
path; it does not silently retry partly drawn pixels. Failure to create the
requested main MSAA target remains a renderer failure, consistent with the
existing refusal to silently lower the selected sample count.

## Performance evidence and rejected versions

The fixture measures GPU elapsed time around the entire generated frame,
including its clear, smoke work, copies, mask/composite/replay, MSAA resolve and
SMAA where selected. It uses 64 overlapping full-screen smoke quads at
3200×2000, four warmup frames followed by ten measured frames, and repeats in
original/separate/separate/original order. No build or second GPU test runs during
timing. This is a controlled overdraw workload, not whole-game FPS: it excludes
game simulation, window presentation and compositor scheduling.

The final numerical results and binary identities are retained in
[the measurement record (reference)](HISTORICAL-REFERENCES.md#ref-6565f3305c55). All four AA modes
regressed in the earlier accepted stencil measurements. At 2× MSAA, the original
path averaged about 28.2 milliseconds and the separate path about 60.7
milliseconds. Exact edge preservation costs more than the multisample blending
it replaces on this GPU. AA off and SMAA already render their scene into a
single-sample target, so this extra separation offers no sample-count saving.

Final repeat (same frozen fixture, original/separate/separate/original):

| AA | Original GPU frame | Separate smoke GPU frame | Frame-time increase |
| --- | ---: | ---: | ---: |
| off | 25.99 ms | 31.25 ms | 20.2% |
| msaa2 | 30.01 ms | 60.64 ms | 102.1% |
| msaa4 | 29.87 ms | 87.93 ms | 194.3% |
| smaa | 32.94 ms | 35.77 ms | 8.6% |

Both routes in this table share the opt-in multisample texture attachment type;
only routing differs. The ordinary disabled build uses renderbuffers. These
figures isolate the added smoke path and are not displayed game FPS.

Three approaches were investigated. The first sampled the edge mask in the
ordinary smoke fragment shader and was especially slow. The retained version
uses stencil rejection and keeps the ordinary shader unchanged. An instanced
16-pixel tile replay was also tried to avoid replay rasterisation across large
interiors. It was slower and introduced small interpolation differences (up to
9 RGB levels in the overlap fixture), so it was removed. Its failed results
remain in `local/smoke-pass-20261102/gpu-tiles/` and `benchmark-tiles/` rather than
being relabelled as passes. Temporary per-stage synchronisation diagnostics were
removed from the retained implementation.

These measurements reject default activation on this machine. They do not prove
all GPUs or all workloads will behave identically. A future attempt must first
capture a real smoke-heavy workload with confirmed routing and measure complete
frame time. Any less expensive compositing approximation needs its own visual
acceptance; the current pixel tests are not permission to relax edge handling.

## Verification and reproduction

`native-smoke-pixels-test` is a real OpenGL fixture, deliberately outside CTest
so it is run only through an owned private display. It compares original and
separate rendering across 11 scenes: alpha/additive mixtures, foreground and
sloped depth, prior AA lines, offscreen/fractional bounds, long overlap, stream
capacity pressure, in-frame readback, interleaved opaque/other effects and final
HUD drawing. It also checks texture-update revocation, frontend bypass and
resizing. The final streamed and direct-submission tests are pixel-exact in all four AA
modes (88 scene comparisons plus eight resize comparisons). All 97 CTests pass
with the feature absent and again with it enabled. Existing shadow GPU fixtures
also pass with the opt-in attachments at 0, 2 and 4 samples. The
fixture uses synthetic textures to isolate renderer behaviour; that is distinct
from the source catalogue reproduction and from gameplay acceptance.

Build normally, then run:

```sh
python3 scripts/check_smoke_gpu.py --runtime <existing-gamescope-usr-directory> --output <new-local-directory>
```

Add `--benchmark` for GPU frame timing or `--suite` for the existing CTest suite.
Set `GP_RENDER_STREAM=0 GP_RENDER_BATCH=0` before the fixture runner to check
direct submissions. The fixture explicitly opts into the smoke capability and
alternates texture tags for its reference/candidate draws. The runner pins the
executable hash, isolates the display and silent audio, and cleans only its owned
processes. Keep raw logs and run benchmarks sequentially. Do not infer success
from the presence of `pixels.json`: every recorded return code must be zero.

Reproduce the asset catalogue without writing it:

```sh
python3 scripts/catalog_smoke.py --data local/oem-v1.19.2-game-data --header src/render/smoke_catalog.h --evidence evidence/smoke-assets-20261102.json --check
```

The measurement record records the completed suite/direct/pixel checks and
preservation hashes. Other GPU vendors/drivers, full campaign smoke encounters,
all replacement art, Windows and user visual acceptance are unverified. There
is no Windows-specific API in this path, but that is not Windows test evidence.

## Rollback and maintenance

The normal binary is still the preserved pre-experiment executable. Its identity
and the original INI/save hashes are in
`local/smoke-pass-20261102/baseline/identity.json`. The candidate is separate and
uses a copied INI. No ordinary launch environment enables the new feature.
For a source rebuild, leaving `GP_RENDER_SMOKE` unset keeps the original draw
path. Do not overwrite the user's current INI or saves when changing binaries.
If changing ordinary vertex/depth arithmetic, blend equations or stencil
ownership, review this helper and rerun the pixel fixtures before enabling it.
