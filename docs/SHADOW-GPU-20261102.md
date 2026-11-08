# GPU stencil shadows and optimization — 2026-11-02

**Historical hard-shadow checkpoint.** The later
[2026-11-03 feather update](SHADOW-FEATHER-20261103.md) adds a narrow GPU edge
feather and changes shared opacity to approximately 70%. Measurements, hashes
and appearance settings below remain those of this original checkpoint.

The normal native build now calculates shadow coverage on the GPU. It retains
hard, near-black, straight-down shadows for the player and catalogued vehicles,
including offscreen vehicles within the selected distance. Source model detail,
update rate, opacity, draw distance and antialiasing have not been reduced.
[SHADOWS.md](SHADOWS.md) is the full current implementation guide; this report
preserves the change, tests, measurements and their limits.

## Implementation and reasons

The previous GPU involvement was mainly drawing triangles already prepared by
the CPU. In changing scenes, the CPU rebuilt silhouette unions, clipped them
against receiving surfaces, subtracted higher surfaces and projected the result.
The new path keeps source meshes resident in GL buffers and passes current poses
as uniforms. Vertex/geometry shaders and stencil operations perform projection,
coverage union and blocking. Final compositing replays the exact original
receiver coordinates/depth, so a road behind a ship cannot simply paint over it.

The renderer now allocates packed depth24/stencil8 targets with the exact selected
sample count. Closed downward volumes use depth-fail stencil counting and depth
clamp. Seven temporary count bits and one union bit allow batches of 127 source
triangles without wrap-to-zero errors. Blocker clipping can double a triangle,
so those batches use 63 inputs. The counter is folded into persistent coverage
between batches. Receiver ownership excludes the casting vehicle and its parts;
other vehicle hulls use the same rules regardless of size. Coverage is consumed
once per sample during compositing, avoiding duplicate-receiver darkening.

Three additional optimizations matter. Exactly horizontal receiving sets use
direct GPU projection into the stencil mask, avoiding volumes and count/fold
passes. CPU bounds are shared for exact matching poses and reused by offscreen
selection and submission. Shader locations and immutable source buffers are
cached, and per-caster work is scissored to receiver screen bounds. There is no
GPU readback in the normal shadow path. The CPU still reconstructs receivers,
builds the spatial index, follows model lifetime and applies ownership/distance
checks; this work is not described as fully GPU resident.

`GP_SHADOW_BACKEND=cpu` explicitly selects the former implementation for
comparison or recovery. F2/F3/F4 and the existing INI keys retain their meanings.
The player now joins the shared GPU manager; queue staging retains suppression
identity rather than preparing a CPU mesh. Source integration, model lifetime
hooks and source assets are preserved.

## Corrections found during implementation

The initial stencil prototype passed near-camera fixtures but lost shadow
coverage at longer distances. Treating equal rounded depth as inside a blocker
let a receiver erase its own shadow. A stricter depth comparison corrected the
simple distant-plane case, but a larger sloped scene revealed further loss:
reprojecting reconstructed world coordinates did not reproduce original depth
samples accurately enough.

Blocker caps now reuse original receiver clip coordinates. A small inward cap
allowance of approximately one depth24 step is signed according to the camera's
side of the plane, so views from below also remain outside the receiver's own
blocker. The final colour replay has no polygon offset or receiver lift and
continues to require exact depth. The volume shader and final replay are
separate: an allowance for classifying blockers does not move a black decal in
front of foreground geometry.

The early prototype was not faster overall on a cache-friendly scene. The exact
flat-road specialization removes unnecessary GPU volume work and improves that
case. A draft benchmark also had an unsigned coordinate error on its negative
half; it was corrected before the results below. Early prototype, invalid-grid
and pre-correction coverage timings under the local artifact directory are
investigation history, not accepted measurements.

## Performance measurements

Tests used Mesa Intel Iris Xe Graphics (RPL-P), Mesa 26.0.8, a private headless
compositor, a 1280×960 framebuffer, exact 2× MSAA, 36 casters and 10,000 receiving
triangles. Each scenario alternated CPU/GPU runs twice, excluded ten warmup
frames and timed 90 frames per run. The flat scenario repeatedly reuses ten
exact Havoc poses. The sloped scenario uses 36 distinct source meshes with
continuously changing yaw. No build, CTest run or other private GPU probe ran
alongside the accepted timing runs.

“CPU submission” includes receiver collection/indexing, pose handling and shadow
submission. Driver calls can wait for the GPU, so it is wall time, not a pure CPU
cycle count. “Complete” additionally waits for GPU work with a colour resolve
and one-pixel readback. Both exclude original scene drawing, which was completed
before the timer, and exclude display presentation. The completion measurement
includes synchronization/resolve overhead, not just shader execution.

| Scenario | CPU submission: former → GPU path | Reduction | Complete shadow work: former → GPU path | Reduction |
| --- | --- | --- | --- | --- |
| Cached poses on flat roads | 2.607 → 1.159 ms | 55.5% | 4.912 → 2.761 ms | 43.8% |
| Changing poses on slopes | 11.806 → 1.503 ms | 87.3% | 14.305 → 5.160 ms | 63.9% |

These are two-run means. Flat completion ranged from 4.107–5.716 ms for CPU and
2.577–2.944 ms for GPU. Sloped completion ranged from 13.862–14.749 ms for CPU and
5.020–5.299 ms for GPU. Results depend on scene, driver scheduling and this
integrated GPU. They do **not** mean 44–64% higher game FPS. Cold shader compilation
and first source uploads are excluded from the timed means and can cause a
first-use hitch. The full volume path still uses more GPU work than the flat
specialization, and missing scene geometry is not fixed by higher GPU throughput.

Accepted raw timings are under `local/shadow-gpu-stencil-20261102/bench-accepted-flat/`
and `bench-inset-slopes/`. The benchmark prints nonempty coverage counts and
captures PPM output. On the flat scene, CPU/GPU images differ at 34 pixels, with
no missing interior pixels outside a two-pixel silhouette-boundary band. On
slopes, 533 pixels differ; no fully lost interior pixels or new dark regions
outside that band were found, but four interior pixels have half coverage in the
GPU result instead of full CPU coverage. This is **not a bit-identical raster
claim**. The earlier large loss of coverage is gone; controlled depth fixtures
and the bounded gameplay views pass. Broader visual acceptance remains separate.

## Validation

- All 97 CTests pass. The existing lifecycle fixture now exercises GPU dispatch,
  original-flat suppression and absence of CPU mesh preparation/projection in
  GPU mode. Vehicle tests cover offscreen distance, expiry, cached bounds and
  fixed backend lifetime as well as the original CPU path.
- Address/undefined-behaviour sanitizer builds pass for vehicle selection and
  receiver tests. Leak detection was disabled for the traced environment.
- `native-shadow-stencil-test` passes on the Intel GPU at 0, 2 and 4 samples.
  Cases include 600 overlapping/mixed-winding faces, closed volumes with the
  camera inside, higher/partial blockers, own-vehicle exclusion, small other
  vehicles, duplicate receiver opacity, sloping receivers, far depth, underside
  views, a distant tiled slope and immediate same-frame UI drawing. The distant
  tiled-slope interior has zero missing pixels in its 200-sample check.
- A 45-second private game run at 3200×2000, exact 2× MSAA, 4× AF and nearest
  filtering completed F4 OFF/ON captures. GPU backend selection was logged;
  shadow summaries contain no build/capacity errors. Inspected captures show
  hard shadows present before the toggle and absent while disabled. Free-camera
  traffic moves between captures, so they are not a deterministic pixel oracle.
- That run used copied settings/saves and hardware-free silent audio. The owned
  native child was gone after cleanup, the compositor returned 0, and all private
  audio process groups/runtime were removed. It does not establish normal menu
  Quit, sound quality, full campaign completion or the user's exact cone view.

Pixel artifacts are in `gpu-accepted/`; gameplay artifacts are in `run-final/`;
test and sanitizer logs are named in
[the evidence JSON (reference)](HISTORICAL-REFERENCES.md#ref-ba610d24771c). The 612 frozen-oracle
cases remain tests of the retained CPU primitives, not evidence that GPU stencil
output is byte-identical to CPU polygon output.

## Build identity, preservation and recovery

Source baseline before this work: `9e2525c`. The normal executable was rebuilt;
no launcher, user configuration, campaign save or retired Wine/DLL installation
was replaced. The normal INI hash remains
`b520726a55f108ccbb30bc452fd84dacec7e8d0991cb6b5302d7cdf71a79e86f`, and the saved
control CFG remains `5780cdf606e160746b1944ec28f521c048407d19342eb5e9db1d8db713780583`.

The gameplay-tested executable hash is
`7de8be536e934f8c5c359aaa6517fa5f9b56056375ae9c37b2faf0ac796deb75`.
The final executable hash is
`cb1acf7c7c122e8579233aa2785a60f753229026a1b8f9d8eaaf1d57b8cea57b`.
A final explanatory-comment rebuild changed debug metadata. After removing debug
sections and the build-ID note, the tested and final binaries compare byte for
byte, both hashing to
`9718b2f6d46dfa80d84c8ccd0ca7ac8a87e65ebc919c944fda2dd271af18c3cb`.
The evidence records final build artifact hashes separately from the pinned
gameplay-tested hash. Benchmark logs preceded that comment-only rebuild.

For a diagnostic fallback, start with `GP_SHADOW_BACKEND=cpu`. For full binary
rollback with the game closed, use
`local/shadow-gpu-stencil-20261102/baseline/gpolice-native`, preserving the current
INI and saves. Original source geometry and archived reports remain intact.

The receiver model still cannot see unsubmitted/back-facing roofs or keyed
cutouts. Finite depth precision limits almost-coplanar surfaces; unknown custom
meshes, every camera/vehicle overlap, other GPU drivers and Windows remain
unverified. The port continues to target OpenGL 3.3; the geometry shader emits at
most 48 vertices, below the documented minimum output limit in the
[Khronos geometry-shader reference](https://wikis.khronos.org/opengl/Geometry_Shader).
