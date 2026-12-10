# Batched vehicle shadows (stage 3) · 8 December 2026

GPU stencil shadows are now drawn for the whole frame at once instead of one vehicle at a time. The renderer uploads every receiving surface once and sets the camera once. It then draws the vehicles in **groups whose screen rectangles do not touch**, so the mask, edge filter and final darkening framebuffers are bound once per group rather than once per vehicle. Vehicles whose rectangles overlap stay in their original order in different groups, so overlapping shadows still darken twice.

Pictures do not change. Colour, depth, stencil and the OpenGL state left after shadows matched stage 2 byte for byte on both architectures. That held for hard edges, the six-pixel feather and five other radii, at 0, 2 and 4 MSAA samples, and on Mesa llvmpipe. On GL 3.1, where the game uses the CPU shadow projector, output is also unchanged. In game, the shadow work itself became cheaper in every shadowed city view on both architectures: 0.07–0.31 ms a frame on x86-64 and 0.04–0.21 ms on i686 in timed-parts flights, and 0.38 ms in the x86-64 profile. *(The `city-turn` part of these figures is corrected below: 0.18–0.63 ms.)* *(8 December, corrected on 9 December below:)* Whole-frame FPS on this workstation changed by less than flights differ from one another, because the traffic, and with it the original engine's work, differs from flight to flight. Without that variation, the 36-vehicle fixture completes its shadow pass 23–84 % faster.

**Correction, 9 December 2026.** The `city-turn` section of every flight began before Mission 1 had finished starting, and it timed the city loading. Re-analysed from one second after the city appeared, the same flights show the following:

* **x86-64, soft shadows:** `city-turn` rose from 123.5 to 134.1 FPS (+8.6 %). Every stage 3 flight was faster than every stage 2 flight.
* **Shadow work per frame in `city-turn`:** 0.18–0.63 ms less, on both architectures.
* **Other modes and architectures:** the changes, from −3.5 % to +8.8 %, stay within the spread that remains because each flight simulates different traffic.

The routes now wait for the city, and a fixed benchmark clock with CPU pinning made paired test flights repeat. [Corrected tables](#correction-9-december-2026) · [Investigation](BENCH-DETERMINISM-20261209.md)

This is [roadmap stage 3 (reference)](HISTORICAL-REFERENCES.md#ref-4b3b0a4bab1c). The [shadow guide](SHADOWS.md) describes the rest of the shadow renderer.

## What changed

**One renderer call per frame.** [vehicle_shadows.c](../src/render/shadows/vehicle_shadows.c) used to call the stencil renderer once for each vehicle with that vehicle's receiving triangles. It now gathers every contributing vehicle of the frame, in the same order, into one caster list. Their receiving triangles go into the existing 32,768-triangle transfer buffer, one consecutive range per vehicle. It calls the renderer once at the end of the frame (`stencil_flush`). Caster selection, distance fading, ownership, receiver selection and the CPU path are unchanged.

**Shared set-up in the renderer.** [native_shadow_stencil.inc](../src/render/shadows/native_shadow_stencil.inc) `gp_render_shadow_stencil` now takes the caster list and the receiver array ([interface](../src/render/shadows/native_shadow_stencil.h)). For each call it:

1. flushes earlier draws and validates every caster as before;
2. computes each caster's values exactly as the one-vehicle code did (`stencil_job_prepare`): the receiver screen bounds, the flat-receiver test, the flat projection bounds, the scissor rectangle including the feather margin, and the basis, origin and ceiling uniforms;
3. uploads all receivers with one `glBufferData` and sets the camera, eye, projection and depth uniforms of both coverage programs once;
4. sets the shared stencil, scissor, depth-mask, culling and vertex-array state once;
5. assigns groups and draws them (below);
6. restores the renderer's state once, as the one-vehicle code did after each vehicle.

**Groups.** A caster's rectangle is its scissor, the one rectangle that all of its clears, coverage, blocker, mask, resolve, filter and darkening operations use. Each caster joins the first group after the groups of all earlier casters whose rectangles overlap its own. Groups are drawn in order. Within a group the casters keep their submission order, and no two rectangles overlap. Two casters with overlapping rectangles are therefore always drawn in their original order.

For each group (`stencil_group`):

| Phase | Before (per vehicle) | Now (per group) |
| --- | --- | --- |
| Mask framebuffer | bound for each vehicle | bound once; each caster clears its own rectangle, then draws coverage, blockers and its mask copy |
| MSAA resolve | one framebuffer pair binding and one blit per vehicle | one binding, then one scissored blit per caster |
| Edge filter (radii other than 6) | filter framebuffer bound for each vehicle | bound once; one scissored filter draw per caster |
| Scene framebuffer, composite program, receiver attributes, blending | set for each vehicle | set once; one darkening draw per caster with its own opacity and mask bounds |

The scissor box left behind after shadows is set to the last submitted caster's rectangle, as one-vehicle drawing left it. The scissor test itself is off, so nothing reads it, but this keeps all post-shadow state identical.

## Why the pixels are identical

Every operation for one caster reads and writes only inside that caster's rectangle. The stencil and colour clears are scissored. Coverage, blocker and mask-copy draws are scissored. Resolve blits copy exactly the rectangle. The filter and composite read the mask only inside the caster's mask bounds, which are the same rectangle. The darkening draw writes scene colour and the union stencil bit only inside it. Two casters whose rectangles do not overlap therefore touch disjoint pixels of every buffer, and the order in which their operations run cannot change any result. Casters whose rectangles overlap keep their original relative order.

Each caster's draws are the same OpenGL draws with the same inputs. Shaders, geometry, uniforms, depth rules, the 127-source and 63-blocker count batches, the filter kernels and the MSAA resolve are unchanged. Receiver vertices are the same floats at an offset in a larger buffer.

The mask framebuffer shares the scene's depth/stencil attachment, as stage 2 already did. The new code uses no OpenGL feature that stage 2 did not use, so a driver that ran stage 2 runs stage 3.

## Settings and diagnostics

There is no new player setting. Batching applies wherever GPU stencil shadows run: the full OpenGL 3.2 renderer with `[Shadows] Setting` 2–5. With OpenGL 3.0/3.1 and the 1.4–2.1 legacy renderer the game uses the CPU shadow projector, which is unchanged. This includes the ThinkPad T43.

| Control | Meaning |
| --- | --- |
| `GP_SHADOW_BATCH` unset or `1` | Group screen-disjoint casters (normal). |
| `GP_SHADOW_BATCH=0` | Diagnostic: every caster in its own group, in submission order. Pictures are identical; only the number of framebuffer and state changes differs. The receivers are still uploaded once per frame. |
| `GP_SHADOW_BATCH` other values | Shadow initialization fails with `GP_SHADOW_BATCH must be 0 or 1`. |
| `GP_SHADOW_TRACE=1` | The `[vehicle-shadows]` line ends with `batches=N`, the number of renderer calls that frame (normally 1). |
| `GP_FRAME_LOG` | Two new last columns: `shadow_casters` (GPU stencil casters drawn in the frame) and `shadow_groups` (groups they formed). Both are 0 with shadows off or on the CPU projector. [Frame log (reference)](HISTORICAL-REFERENCES.md#ref-9d9646df8738) |

`GP_SHADOW_BATCH` is read with `GP_SHADOW_FEATHER` when the first GPU shadow is drawn in a GL context. It writes no setting.

## Capacity and failure

| Bound | Behaviour |
| --- | --- |
| 32,768 receiving triangles per renderer call | The frame's casters share the existing transfer buffer (about 2.63 MiB) and one GL stream buffer of the same size. If a caster's selection does not fit beside the earlier casters, the batch so far is drawn and the caster is selected again into the empty buffer. Each caster keeps its own 32,768-triangle limit, as before. A selection that overflows an empty buffer is counted as a failed caster, as before. |
| Caster list | 64 entries at creation, doubling as needed. If doubling fails, the batch so far is drawn first, so no shadow is dropped. |
| Renderer job lists | Two arrays sized to the largest batch seen, grown on demand. Allocation failure is a renderer failure (`Stencil batch allocation failed`), like other GL submission failures. |
| Grouping | Pairwise rectangle tests, quadratic in the frame's caster count (32 casters: under 500 tests). |

## Verification

### Byte-for-byte comparison with stage 2

The stage 2 renderer sources (`native_shadow_stencil.inc`, `native_shadow_stencil.h`, `vehicle_shadows.c`, `native_shadow_surfaces.c`) are identical at stage 2 commit `b3fd739` and at `cf9082d`, the base of this change. The baseline was built from `cf9082d` in a private tree.

[tests/shadow_batch_compare.c](../tests/shadow_batch_compare.c) uses only the public vehicle-shadow and renderer interfaces, so the same file builds against both. It renders ten scenes of 400 × 300 pixels and writes three files for each:

* `NAME.rgb`, the final frame after a depth-tested world packet and an alpha-blended UI packet drawn after shadows;
* `NAME.ds`, the scene depth/stencil buffer (`GL_UNSIGNED_INT_24_8`) read straight after the shadows;
* `NAME.state`, 57 lines of OpenGL state left by the shadows: bindings, enables, depth, stencil, blend, scissor, viewport, masks, clear values, vertex attributes and the 2D textures of units 0–3.

| Scene | What it covers |
| --- | --- |
| `distant` | Six casters far apart over flat ground |
| `adjacent` | Footprints touching or 0–20 pixels apart, rows touching along z, a rotated pair meeting diagonally |
| `overlap` | A chain of three overlapping boxes, two identical footprints (must darken twice), a concave L under a scaled hull |
| `heights` | Ground, a raised painted deck, a ramp, a lowered floor and an unpainted overhang; casters on one level, straddling the deck edge and over the ramp (flat, volume and blocker paths in one frame) |
| `owners` | A caster's own body excluded beside a small receiving vehicle and a neighbour |
| `fade` | Six casters at distances 632–763 against an 800 limit: full to faded opacity, some overlapping |
| `many` | 40 rotated, scaled casters at heights 250–750 over 80 sloped tiles |
| `inside` | Camera inside one caster's downward volume (depth-fail counting) beside two others |
| `oblique` | Oblique camera over a slope and a raised block, nine casters at 4× scale |
| `underside` | Camera below the receivers looking up |

[scripts/compare_shadow_batches.py](../scripts/compare_shadow_batches.py) runs the fixture from both builds at every configuration: GL 3.2 at 0, 2 and 4 samples with radii 0 (hard), 1, 6, 12, 17, 48 and 512, and GL 3.1 (CPU projector) at 0, 2 and 4 samples with radii 0 and 6. It also runs the stage 3 build with `GP_SHADOW_BATCH=0`. Both stage 3 runs must match stage 2 in every file. It then compares the final frames of the 36-caster `shadow-gpu-benchmark` (flat, large floor, and moving over slopes) the same way.

| System | Configurations | Files compared | Benchmark frames | Result |
| --- | --- | --- | --- | --- |
| x86-64, GTX 1660 SUPER, NVIDIA 580.196.07, EGL offscreen | 27 | 810 per stage 3 run | 9 | all identical |
| i686, same GPU and driver | 27 | 810 per stage 3 run | 9 | all identical |
| x86-64, Mesa 25.2.8 llvmpipe, private Xvfb | 8 (0 and 4 samples; radii 0 and 6; GL 3.2 and 3.1) | 240 per stage 3 run | 6 | all identical |

Fixture `shadow-batch-compare`: stage 2 `e796950e…` / stage 3 `bf2df021…` (x86-64), `ec9578b5…` / `c11a8bff…` (i686).

Groups the stage 3 build formed in these scenes (4× MSAA; `GP_SHADOW_BATCH=0` gives one group per caster):

| Scene | Casters | Hard | 6 px | 48 px | 512 px |
| --- | ---: | ---: | ---: | ---: | ---: |
| distant | 6 | 1 | 1 | 5 | 6 |
| adjacent | 9 | 5 | 5 | 8 | 9 |
| overlap | 8 | 3 | 3 | 8 | 8 |
| heights | 8 | 6 | 6 | 8 | 8 |
| fade | 6 | 2 | 2 | 6 | 6 |
| many | 40 | 13 | 14 | 27 | 40 |

Wide radii enlarge every rectangle, so fewer casters can share a group. At 512 pixels every rectangle covers the view and the frame falls back to one group per caster. It still keeps the single upload and shared set-up.

**Differences found on the way.** Two intermediate versions also passed every pixel and depth/stencil comparison:

* The first grouped only consecutive casters. It needed more groups, for example 7 rather than 5 for `adjacent` and 5 rather than 3 for `overlap`.
* The second used the current grouping but left the scissor box at the last caster drawn rather than the last submitted. Only the `.state` files differed, in the `scissor_box` line.

In one of those runs a single stage 2 frame (x86-64, 4×, radius 48, `many`) differed from both stage 3 runs in 1,056 bytes, at most 14 steps. Run three more times each, the stage 2 and stage 3 builds both gave the stage 3 image every time. That was variation in the baseline run, not a stage 3 difference. The final comparisons have no differences.

### Regression tests

* `vehicle-shadows-test` adds two checks: three casters reach the renderer in one call, in order, with consecutive receiver ranges; and two casters of 20,000 receiving triangles each cause two calls, each caster keeping its own limit.
* `native-shadow-live-test` checks the batched callback contract.
* `native-shadow-stencil-test` passed at 0, 2 and 4 samples and radii 0, 1, 6, 17, 48 and 512, with `GP_SHADOW_FEATHER` 0 and 1, on both architectures (18 runs each).
* The full CTest suite, run inside the offline build environment, passed 121 of 129 tests, including every shadow test. The other eight are the environmental failures recorded on [6 December (reference)](HISTORICAL-REFERENCES.md#ref-7c4eff562e21): three not run because they need the project `.venv` or verified OEM data, two that need the private asset packs beside the build directory, two mouse-menu checks of lifted code, and `native-haze-pixels`. That last one fails the same way with the stage 2 build in the sandbox, because llvmpipe will not allocate exactly two samples.

### Fixture timing

`shadow-gpu-benchmark` draws 36 gunships over 10,000 receivers at 1280 × 960 with six-pixel feathering, 90 measured frames. "Submit" is CPU time to submit the shadows; "complete" adds a readback that waits for the GPU. One run of each, recorded by the comparison script on NVIDIA. The all-disjoint layout is the best case for grouping.

| Arch | Samples | Scene | Stage 2 submit / complete ms | Stage 3 submit / complete ms | `GP_SHADOW_BATCH=0` submit / complete ms | Complete time change |
| --- | ---: | --- | ---: | ---: | ---: | ---: |
| x86-64 | 0 | flat, cached poses | 1.61 / 2.08 | 0.72 / 0.92 | 1.20 / 1.63 | -56% |
| x86-64 | 0 | one large floor | 0.93 / 1.35 | 0.14 / 0.22 | 0.61 / 1.02 | -84% |
| x86-64 | 0 | moving over slopes | 2.10 / 2.56 | 1.27 / 1.69 | 1.66 / 2.65 | -34% |
| x86-64 | 2 | flat, cached poses | 2.42 / 3.04 | 0.98 / 1.46 | 1.70 / 2.26 | -52% |
| x86-64 | 2 | one large floor | 1.85 / 2.28 | 0.38 / 0.79 | 1.14 / 1.63 | -65% |
| x86-64 | 2 | moving over slopes | 2.57 / 3.42 | 1.59 / 2.28 | 2.27 / 3.05 | -33% |
| x86-64 | 4 | flat, cached poses | 2.41 / 3.01 | 0.96 / 1.41 | 1.70 / 2.30 | -53% |
| x86-64 | 4 | one large floor | 1.79 / 2.21 | 0.38 / 0.72 | 1.12 / 1.62 | -67% |
| x86-64 | 4 | moving over slopes | 2.57 / 3.63 | 1.51 / 2.68 | 2.22 / 3.26 | -26% |
| i686 | 0 | flat, cached poses | 1.89 / 2.34 | 0.87 / 1.11 | 1.40 / 1.83 | -53% |
| i686 | 0 | one large floor | 1.08 / 1.40 | 0.17 / 0.26 | 0.74 / 1.30 | -81% |
| i686 | 0 | moving over slopes | 2.54 / 3.04 | 1.63 / 2.09 | 2.20 / 2.96 | -31% |
| i686 | 2 | flat, cached poses | 2.99 / 3.31 | 1.20 / 1.62 | 2.08 / 2.45 | -51% |
| i686 | 2 | one large floor | 2.28 / 2.58 | 0.54 / 0.93 | 1.44 / 1.75 | -64% |
| i686 | 2 | moving over slopes | 3.22 / 3.79 | 2.04 / 2.60 | 2.87 / 3.53 | -31% |
| i686 | 4 | flat, cached poses | 3.07 / 3.41 | 1.24 / 1.57 | 2.10 / 2.39 | -54% |
| i686 | 4 | one large floor | 2.29 / 2.71 | 0.53 / 0.93 | 1.42 / 1.67 | -66% |
| i686 | 4 | moving over slopes | 3.22 / 3.90 | 2.10 / 2.99 | 2.91 / 3.83 | -23% |

`GP_SHADOW_BATCH=0` shows how the saving splits. In the flat scenes the single upload and shared set-up give roughly 30–45 % of the saving and grouping the rest. The moving-slope `GP_SHADOW_BATCH=0` figures vary by more than the difference between single runs.

## In-game measurements

### Method

* **Route.** [bench/shadow-mission1.txt](../bench/shadow-mission1.txt) (`eb5966b2…`), pushed through `GP_BENCH_INPUT`. Mission 1 from the menu, then sections `intro` (9 s), `city-turn` (D held 12 s), `city-ahead` (level, 20 s), `dive` (Down held 3 s) and `ground` (looking down, 12 s). The craft hovers at its start point throughout. It keeps the busiest shadow views of [t43-mission1.txt](../bench/t43-mission1.txt) and holds them longer.
* **Players.** Stage 2: the installed `367d90c4…` (x86-64) and `9920402d…` (i686) built from `cf9082d`. Stage 3: `77970271…` (x86-64) and `15f29932…` (i686). Copies sat in private `before/` and `after/` folders with an `assets` link.
* **Disc.** PC OEM v1.19.2 snapshot `local/original-v2.gpn` (`26102bf8…`) and `local/data-view-v2`.
* **Settings.** The tracked template `config/GPoliceNative.ini` (`74afc4db…`), copied for each flight with 1920 × 1080 fixed windowed output, VSync off, `DrawDistancePercent=100`, `OpacityPercent=70` and `AttractLog=false`. Soft: `Setting=5`, `SoftnessPixels=6`. Hard: `Setting=5`, `SoftnessPixels=0`. Off: `Setting=0`.
* **System.** GeForce GTX 1660 SUPER, NVIDIA 580.196.07, SDL offscreen video through NVIDIA EGL, `__GL_SYNC_TO_VBLANK=0`, SDL dummy audio, a private HOME, XDG tree and empty saves for every flight.
* **Order.** For x86-64 then i686, for soft, hard and off, two blocks of stage 2, stage 3, stage 3, stage 2: 48 flights from 23:01 to 23:57 AEST on 8 December. Then one `GP_FRAME_PARTS=cpu` flight per build, mode and architecture (12 flights, to 00:09), and one soft flight per build and architecture under the private stack sampler (4 flights, to 00:14). No other GPU or build work ran meanwhile. Every flight exited normally with the GPU stencil backend (or shadows off).
* **Measure.** FPS is gameplay frames divided by their summed presented intervals in a section, leaving out the first interval of each section. Casters and groups come from the new frame-log columns, so only stage 3 reports them.

### Frame rates · 8 December 2026

*Superseded on 9 December 2026 for `city-turn`: that section included the mission load. See the [correction](#correction-9-december-2026). The `city-ahead` and `ground` rows started after the load and stand.*

| Arch | Mode | Section | Stage 2 FPS (4 flights) | Stage 3 FPS (4 flights) | Change | Stage 2 flights | Stage 3 flights | Stage 2 / 3 p95 ms | Stage 3 casters / groups per frame |
| --- | --- | --- | ---: | ---: | ---: | --- | --- | ---: | ---: |
| x86-64 | soft | city-turn | 150.5 | 156.5 | +4.0% | 140, 162, 162, 138 | 144, 145, 171, 166 | 12.78 / 11.23 | 13.5 / 3.3 |
| x86-64 | soft | city-ahead | 147.7 | 160.6 | +8.8% | 150, 150, 145, 146 | 148, 190, 156, 149 | 7.83 / 7.23 | 31.9 / 10.1 |
| x86-64 | soft | ground | 503.9 | 514.6 | +2.1% | 506, 508, 508, 494 | 520, 515, 517, 507 | 2.09 / 2.05 | 1.3 / 1.1 |
| x86-64 | hard | city-turn | 170.3 | 165.0 | -3.1% | 170, 170, 172, 169 | 142, 172, 172, 174 | 11.54 / 10.95 | 13.6 / 2.6 |
| x86-64 | hard | city-ahead | 151.0 | 150.6 | -0.2% | 148, 151, 153, 152 | 145, 142, 157, 159 | 7.50 / 7.67 | 36.6 / 9.0 |
| x86-64 | hard | ground | 513.1 | 521.5 | +1.7% | 511, 515, 522, 505 | 519, 525, 520, 522 | 2.02 / 1.99 | 1.3 / 1.1 |
| x86-64 | off | city-turn | 191.1 | 193.1 | +1.0% | 190, 192, 191, 191 | 193, 194, 192, 193 | 8.96 / 8.90 | 0.0 / 0.0 |
| x86-64 | off | city-ahead | 157.3 | 155.5 | -1.2% | 156, 157, 158, 159 | 157, 159, 152, 154 | 6.93 / 7.05 | 0.0 / 0.0 |
| x86-64 | off | ground | 686.3 | 693.0 | +1.0% | 684, 690, 688, 683 | 693, 694, 691, 694 | 1.52 / 1.51 | 0.0 / 0.0 |
| i686 | soft | city-turn | 200.6 | 212.2 | +5.8% | 209, 206, 198, 189 | 197, 215, 218, 219 | 15.73 / 14.36 | 7.4 / 1.7 |
| i686 | soft | city-ahead | 141.8 | 135.3 | -4.6% | 146, 152, 134, 136 | 133, 139, 135, 134 | 8.03 / 8.26 | 20.8 / 7.1 |
| i686 | soft | ground | 380.2 | 378.3 | -0.5% | 377, 387, 380, 377 | 379, 378, 377, 379 | 2.75 / 2.73 | 1.1 / 1.0 |
| i686 | hard | city-turn | 210.8 | 184.6 | -12.4% | 189, 217, 222, 216 | 155, 148, 219, 217 | 14.43 / 14.56 | 8.3 / 1.6 |
| i686 | hard | city-ahead | 138.7 | 133.8 | -3.5% | 141, 139, 137, 137 | 134, 129, 136, 136 | 8.12 / 8.29 | 24.8 / 7.1 |
| i686 | hard | ground | 381.6 | 380.4 | -0.3% | 370, 383, 386, 387 | 372, 379, 385, 386 | 2.81 / 2.74 | 1.2 / 1.0 |
| i686 | off | city-turn | 232.0 | 230.4 | -0.7% | 229, 237, 236, 226 | 232, 233, 227, 230 | 12.07 / 12.12 | 0.0 / 0.0 |
| i686 | off | city-ahead | 142.0 | 142.9 | +0.6% | 144, 141, 140, 143 | 144, 141, 141, 145 | 7.79 / 7.78 | 0.0 / 0.0 |
| i686 | off | ground | 525.5 | 524.4 | -0.2% | 523, 529, 524, 527 | 532, 521, 521, 523 | 1.95 / 1.98 | 0.0 / 0.0 |

The shadows-off rows run the same code in both builds, and their four-flight averages still differ by up to 1.2 %. In the shadowed city sections single flights spread much further. Stage 2's x86-64 soft city-turn flights ran from 138 to 162 FPS. Two of stage 3's i686 hard city-turn flights ran at 148–155 FPS and two at 217–219, while one of stage 2's ran at 189. Mission traffic and events depend on how many frames the host draws ([demo playback findings](ATTRACT-PLAYBACK-20261208.md)), so each flight sees different vehicles and different engine work. Four flights per build cannot resolve a change the size of the shadow saving, 0.04–0.38 ms of a 4.5–7.5 ms city frame, at most about 6 %. The FPS changes above, including the gains on x86-64 soft and the losses on i686 hard, are within this variation. The parts and profile measurements below separate the shadow work from the rest.

### Where the time went

*The `city-turn` rows below also include the mission load (corrected 9 December below).* `part_shadows_ms` is the CPU time of the world-complete seam: shadow casting, then haze's opaque pass and the world effects ([frame parts (reference)](HISTORICAL-REFERENCES.md#ref-b3f53e5fe8fc)). One flight per build and mode, so each row also carries that flight's traffic.

| Arch | Mode | Section | Stage 2 shadows ms | Stage 3 shadows ms | Stage 2 FPS | Stage 3 FPS | Stage 3 casters / groups per frame |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| x86-64 | soft | city-turn | 0.66 | 0.43 | 170.1 | 175.7 | 13.0 / 2.9 |
| x86-64 | soft | city-ahead | 1.47 | 1.16 | 155.7 | 141.5 | 39.0 / 11.7 |
| x86-64 | soft | ground | 0.37 | 0.35 | 501.9 | 513.1 | 1.4 / 1.1 |
| x86-64 | hard | city-turn | 0.44 | 0.37 | 170.9 | 176.6 | 13.1 / 2.9 |
| x86-64 | hard | city-ahead | 1.09 | 0.84 | 149.5 | 150.9 | 33.8 / 9.0 |
| x86-64 | hard | ground | 0.33 | 0.33 | 505.7 | 519.1 | 1.1 / 1.0 |
| x86-64 | off | city-turn | 0.07 | 0.08 | 196.0 | 196.9 | 0.0 / 0.0 |
| x86-64 | off | city-ahead | 0.15 | 0.15 | 159.8 | 156.9 | 0.0 / 0.0 |
| x86-64 | off | ground | 0.06 | 0.06 | 682.2 | 690.7 | 0.0 / 0.0 |
| i686 | soft | city-turn | 0.53 | 0.39 | 218.0 | 228.2 | 6.9 / 1.8 |
| i686 | soft | city-ahead | 1.43 | 1.22 | 137.2 | 136.2 | 18.4 / 7.3 |
| i686 | soft | ground | 0.56 | 0.57 | 375.2 | 371.1 | 1.4 / 1.1 |
| i686 | hard | city-turn | 0.41 | 0.34 | 216.3 | 229.3 | 7.0 / 1.4 |
| i686 | hard | city-ahead | 1.12 | 1.08 | 141.4 | 134.5 | 22.0 / 6.5 |
| i686 | hard | ground | 0.54 | 0.55 | 377.9 | 372.6 | 1.4 / 1.1 |
| i686 | off | city-turn | 0.14 | 0.13 | 236.4 | 233.3 | 0.0 / 0.0 |
| i686 | off | city-ahead | 0.33 | 0.35 | 140.8 | 135.8 | 0.0 / 0.0 |
| i686 | off | ground | 0.07 | 0.07 | 506.8 | 500.9 | 0.0 / 0.0 |

The shadow seam was cheaper in every shadowed city row on both architectures, and unchanged with shadows off or in the `ground` view (about one caster). The stage 3 x86-64 soft city-ahead flight was cheaper while drawing 39 casters a frame, more than the matrix average of 32. Its FPS was lower than stage 2's single flight, and that difference lies outside the shadow seam. The shadows-off parts flights differ by up to 3.6 % in FPS (i686 city-ahead).

The private stack sampler (2 ms samples, `city-turn` and `city-ahead` frames, soft shadows) attributes CPU time on x86-64 as follows:

| x86-64, ms per frame | Stage 2 | Stage 3 |
| --- | ---: | ---: |
| `gp_render_shadow_stencil`, inclusive | 1.08 | 0.70 |
| `gp_vehicle_shadows_submit`, inclusive | 1.12 | 0.74 |
| `gp_native_shadow_live_world_complete`, inclusive | 1.48 | 1.09 |
| NVIDIA GL driver, own time | 1.70 | 1.35 |
| Original-engine textured polygons (`gp_native_textured_variant_entry`), inclusive | 2.43 | 2.61 |
| All sampled CPU time | 6.39 | 6.29 |

The shadow saving of about 0.38 ms comes almost entirely from fewer driver calls. In the same flights the engine's polygon work rose by 0.18 ms with the traffic, which hid most of the gain in whole-frame time. The i686 sampler resolves only shared-library totals for this executable. There the NVIDIA driver fell from 1.21 to 1.07 ms a frame in the same sections.

### Result · 8 December 2026

*Corrected on 9 December 2026 below.* Batching makes the vehicle-shadow pass cheaper on both architectures with identical pictures. On this workstation at 1080p the city frame is mostly the original engine's work, so the saving is a few per cent of a frame and smaller than flight-to-flight variation on this route. The fixture shows the saving grows with the number of vehicles that can share a group, and with MSAA and soft edges.

<a id="correction-9-december-2026"></a>

### Correction, 9 December 2026

**What was wrong.** The route slept 9 seconds after the first gameplay frames and then started `city-turn`. By then Mission 1 had shown its start view for about 6 seconds and was drawing frames without the city. In every flight, `city-turn` therefore began with roughly 900–1,900 frames that drew no city. A single frame of 3.5–4.9 seconds followed while the city loaded, and only the last 6–7 seconds were flight. The FPS figures counted all of these frames. The length of that one frame, which varied between flights regardless of player, made most of the spread in the table above. The per-frame shadow times and caster counts in `city-turn` were diluted by the empty frames in the same way. [How it was found and fixed](BENCH-DETERMINISM-20261209.md#mission-start)

**Re-analysis.** No flight was rerun. `python3 scripts/bench_shadows.py summary DIR --after-load` re-read every frame log and dropped each frame before the world had been drawn for one second after the empty frames. That is the point the corrected route now waits for. No flight showed a load or empty frames after that point.

Matrix flights, four per player:

| Arch | Mode | Section | Stage 2 FPS | Stage 3 FPS | Change | Stage 2 flights | Stage 3 flights | Stage 3 casters / groups a frame |
| --- | --- | --- | ---: | ---: | ---: | --- | --- | ---: |
| x86-64 | soft | `city-turn` | 123.5 | 134.1 | +8.6% | 123, 124, 124, 123 | 134, 130, 136, 137 | 28.3 / 6.7 |
| x86-64 | soft | `city-ahead` | 147.7 | 160.6 | +8.8% | 150, 150, 145, 146 | 148, 190, 156, 149 | 31.9 / 10.1 |
| x86-64 | soft | `ground` | 503.9 | 514.6 | +2.1% | 506, 508, 508, 494 | 520, 515, 517, 507 | 1.3 / 1.1 |
| x86-64 | hard | `city-turn` | 134.1 | 136.5 | +1.8% | 133, 134, 136, 134 | 132, 138, 136, 140 | 29.0 / 5.6 |
| x86-64 | hard | `city-ahead` | 151.0 | 150.6 | −0.2% | 148, 151, 153, 152 | 145, 142, 157, 159 | 36.6 / 9.0 |
| x86-64 | hard | `ground` | 513.1 | 521.5 | +1.7% | 511, 515, 522, 505 | 519, 525, 520, 522 | 1.3 / 1.1 |
| x86-64 | off | `city-turn` | 169.1 | 171.1 | +1.2% | 169, 171, 169, 168 | 172, 171, 171, 171 | – |
| x86-64 | off | `city-ahead` | 157.3 | 155.5 | −1.2% | 156, 157, 158, 159 | 157, 159, 152, 154 | – |
| x86-64 | off | `ground` | 686.3 | 693.0 | +1.0% | 684, 690, 688, 683 | 693, 694, 691, 694 | – |
| i686 | soft | `city-turn` | 90.2 | 93.9 | +4.1% | 90, 88, 90, 93 | 95, 94, 93, 93 | 28.2 / 6.5 |
| i686 | soft | `city-ahead` | 141.8 | 135.3 | −4.6% | 146, 152, 134, 136 | 133, 139, 135, 134 | 20.8 / 7.1 |
| i686 | soft | `ground` | 380.2 | 378.3 | −0.5% | 377, 387, 380, 377 | 379, 378, 377, 379 | 1.1 / 1.0 |
| i686 | hard | `city-turn` | 95.8 | 92.8 | −3.1% | 98, 94, 96, 95 | 91, 90, 95, 95 | 30.3 / 5.9 |
| i686 | hard | `city-ahead` | 138.7 | 133.8 | −3.5% | 141, 139, 137, 137 | 134, 129, 136, 136 | 24.8 / 7.1 |
| i686 | hard | `ground` | 381.6 | 380.4 | −0.3% | 370, 383, 386, 387 | 372, 379, 385, 386 | 1.2 / 1.0 |
| i686 | off | `city-turn` | 115.8 | 115.6 | −0.2% | 115, 117, 115, 116 | 116, 116, 115, 115 | – |
| i686 | off | `city-ahead` | 142.0 | 142.9 | +0.6% | 144, 141, 140, 143 | 144, 141, 141, 145 | – |
| i686 | off | `ground` | 525.5 | 524.4 | −0.2% | 523, 529, 524, 527 | 532, 521, 521, 523 | – |

Parts flights, `city-turn`, re-analysed the same way:

| Arch | Mode | Stage 2 shadows ms | Stage 3 shadows ms | Stage 2 FPS | Stage 3 FPS | Stage 3 casters / groups a frame |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| x86-64 | soft | 1.50 | 0.96 | 123.2 | 128.4 | 29.9 / 6.6 |
| x86-64 | hard | 0.98 | 0.80 | 124.7 | 133.2 | 29.8 / 6.6 |
| i686 | soft | 2.17 | 1.54 | 85.9 | 91.8 | 28.7 / 7.3 |
| i686 | hard | 1.56 | 1.33 | 91.1 | 92.2 | 29.0 / 5.8 |

One parts flight per player, so the frame rates in this table are single flights.

**Reading.**

* **x86-64, soft:** `city-turn` +8.6 %. All four stage 3 flights (130–137 FPS) beat all four stage 2 flights (123–124). This is a frame-rate gain beyond the spread. Its `city-ahead` +8.8 % includes one stage 3 flight at 190 FPS that drew far less city (1,105 draws a frame against 1,378–1,697).
* **x86-64, hard:** +1.8 % and −0.2 %, within the spread.
* **i686, soft:** `city-turn` +4.1 % (flights 88–93 against 93–95). `city-ahead` −4.6 %: the two fastest stage 2 flights drew 814–870 draws a frame there, against 955–1,106 in the other flights.
* **i686, hard:** −3.1 % and −3.5 %. In the first block both stage 3 flights drew more per frame in `city-turn` (2,105–2,107 draws against 1,886–2,000) and ran at 90–91 FPS. In the second block all four flights ran at 94.6–96.2 FPS.
* **Shadows off:** within ±1.2 %, as before.
* **Shadow work in `city-turn`:** cheaper by 0.54 ms (x86-64 soft), 0.18 ms (x86-64 hard), 0.63 ms (i686 soft) and 0.23 ms (i686 hard). Stage 3 drew 28–30 casters a frame there, not the 7–14 the whole-section averages gave.

**Corrected result.** Batching makes the shadow work cheaper on both architectures with identical pictures. On x86-64 with soft shadows, the busy city turn runs about 9 % faster, outside the flight spread. For the other modes and for i686, the measured frame-rate changes lie within the spread that remains when each flight simulates different traffic. Paired test flights with a fixed benchmark clock and CPU pinning removed that spread ([method](BENCH-DETERMINISM-20261209.md#recommended-method)). A new series with that method is the next measurement; the user asked for it to wait.

## How the optimisation rule was met

The [optimisation rule](DEVELOPMENT.md#optimisation-rule) asks for three things.

1. **Same pictures.** Every frame, depth/stencil buffer and post-shadow state compared above is identical to stage 2, with zero 8-bit steps of difference. The rule's bound is one step.
2. **Every system.** There is no reduced path and no switch by GPU. Every system that runs GPU stencil shadows uses the batched renderer, and it issues only OpenGL calls that stage 2 already made. Systems on the CPU projector are unaffected and were checked unchanged on GL 3.1.
3. **General gain.** The saving comes from issuing fewer framebuffer binds, program and state changes, uniform uploads and buffer uploads. Every driver charges for these calls. It was measured on both architectures in game and in the fixture. The ThinkPad T43 runs the CPU projector, so this change neither helps nor costs it.

## Limitations and next steps

* Each caster still issues its own clear, coverage, blocker, mask-copy, blit, filter and darkening draws, because each uses its own scissor rectangle and uniforms. Merging them into fewer draws would need per-caster bounds inside the shaders, with new exactness checks.
* Grouping tests rectangles, not exact shadow outlines. Two vehicles whose rectangles overlap are kept apart even when their shadows do not touch.
* Large feather radii leave little to group (see the table above).
* Overlapping shadows of different vehicles still darken twice, as in stage 2. Making them darken once is recorded as a [possible later step (reference)](HISTORICAL-REFERENCES.md#ref-ed81fb76c426). It changes pictures, so it is not part of this optimisation.

## Reproduction

From the shared root, with the bundled offline build environment (`.local/build-environment`, SDK digest `c3353a5b…`):

```sh
tools/build-offline gp1
tools/build-offline gp1 --32
```

The comparisons used private build directories under `.local/offline-build/<digest>/`. `gp1-64`/`gp1-32` hold stage 3 and `gp1-64-stage2`/`gp1-32-stage2` stage 2, built from the private copy `.local/shadow-stage2-20261208/gp1` of `cf9082d` with the comparison fixture added. From `gp1`:

```sh
python3 scripts/compare_shadow_batches.py .local/NEW-DIR --baseline STAGE2-BUILD-DIR --candidate STAGE3-BUILD-DIR
python3 scripts/compare_shadow_batches.py .local/NEW-DIR --lib-path ../.local/toolchain/sysroot/usr/lib/i386-linux-gnu \
    --lib-path ../.local/toolchain/sysroot/usr/lib/i386-linux-gnu/pulseaudio --baseline STAGE2-BUILD-DIR-32 --candidate STAGE3-BUILD-DIR-32
python3 scripts/compare_shadow_batches.py .local/NEW-DIR --vendor mesa --quick --baseline … --candidate …
python3 scripts/bench_shadows.py matrix .local/NEW-DIR --baseline 'BEFORE/{bits}/gpolice-native' --candidate 'AFTER/{bits}/gpolice-native' --repeats 2
python3 scripts/bench_shadows.py run .local/NEW-DIR --binary PLAYER --bits 64 --mode soft --parts
```

`{bits}` expands to `build` or `build32`. Each player directory needs an `assets` link beside it, as in an install. Every process gets a private HOME and XDG tree, empty saves, a copied INI and SDL dummy audio. Nothing reads or writes `build/GPoliceNative.ini`. Private results are in `gp1/.local/shadow-batch-20261208/`: `pixel-*` (comparisons), `matrix` (timed flights), `parts`, `profile`, and the superseded `greedy-*` and `layered-noscissor-*` runs.
