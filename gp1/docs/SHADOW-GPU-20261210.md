# Fewer OpenGL calls for vehicle shadows · 10 December 2026

Two changes make GP1's vehicle shadows cheaper for the CPU without changing a pixel. A third, an OpenGL 4 submission, was built, checked and measured, then rejected:

1. **Phase-ordered submission**, for every system that draws GPU stencil shadows (OpenGL 3.2 and later). Within each [group of screen-disjoint vehicles](SHADOW-BATCHING-20261208.md), the renderer now runs one phase at a time for the whole group: all clears, then all flat-ground coverage, all volume counts, all blocker counts, all mask copies, the edge filter, and the darkening. Programs and fixed-function state are set once per phase instead of once per vehicle.
2. **Cheaper receiver capture**, for every renderer that draws enhanced shadows, including the CPU shadow projector on OpenGL 1.4–3.1. The game turns every opaque world face back into world space to find surfaces that can receive a shadow. It now unprojects two vertices at a time with SSE2 and writes a receiver record only for triangles it keeps.
3. **OpenGL 4 submission (rejected).** On drivers with OpenGL 4.0 and `GL_ARB_viewport_array`, one instanced draw covered up to 16 vehicles in most phases. It drew the same pictures but was slower than phase-ordered submission. The user rejected it on 10 December 2026, and it is not in the game. [What was tried](#opengl-4-submission-prototype-rejected)

The user asked for the OpenGL 4 path as a 4.0 feature with fallback, and for the two exact CPU-side leads recorded in the [shadow CPU profile](DEVELOPMENT.md#shadow-cpu-split), on 10 December 2026.

**Result.** Pictures are unchanged. Colour, depth, stencil and the OpenGL state after shadows are byte-identical to the previous code, in 27 fixture configurations on NVIDIA (x86-64 and i686) and 18 on Mesa llvmpipe, for the committed players and for every earlier build. Mission 1 screenshots at the same game frame are identical except inside the frame-rate counter. In game, city frames with shadows ran 3.2–3.9 % faster on x86-64 and 2.1–3.8 % faster on i686, and every new-code city flight beat every earlier-code city flight. The committed players, flown again with soft shadows, gained 4.5–4.8 % on x86-64 and 2.9–3.9 % on i686. The OpenGL 4 prototype was 0.1–0.7 % slower than phase-ordered submission on x86-64 and 0.6–1.4 % slower on i686, and also slower in the fixture.

## Contents

* [What a player sees](#what-a-player-sees)
* [Phase-ordered submission](#phase-ordered-submission)
* [Receiver capture](#receiver-capture)
* [Diagnostics](#diagnostics)
* [OpenGL 4 submission: prototype, rejected](#opengl-4-submission-prototype-rejected)
* [Verification](#verification)
* [In-game measurements](#in-game-measurements)
* [How the optimisation rule was met](#how-the-optimisation-rule-was-met)
* [Limitations](#limitations)
* [Reproduction](#reproduction)

## What a player sees

Nothing changes on screen, and there is no new setting. Shadows cost less CPU time in busy city views, so frame rates there are a few per cent higher. Nothing is greyed out, because no effect changed.

## Phase-ordered submission

[native_shadow_stencil.inc](../src/render/shadows/native_shadow_stencil.inc) `stencil_group` draws one group of casters whose scissor rectangles are pairwise disjoint. Until now it ran every operation of one caster before the next caster, so each caster switched programs, depth, stencil and colour-mask state about ten times: roughly 50 OpenGL calls a caster ([count](DEVELOPMENT.md#shadow-cpu-split)). It now runs each phase for the whole group:

| Phase | Set once per group | Per caster |
| --- | --- | --- |
| Clear | stencil mask, colour mask | scissor, clear |
| Flat-ground coverage | flat program, stencil and colour state | scissor, basis/origin/ceiling, mesh buffer, draw |
| Volume counts, in rounds of 127 triangles | volume program, depth and stencil counting state | scissor, basis/origin/ceiling, mesh buffer, draw |
| Fold after each round | fold program, stencil fold state | scissor, draw |
| Blocker counts, in rounds of 63 triangles, and their folds | as above, with the receiver attributes | scissor, ceiling, draw |
| Mask copy (soft edges) | mask program and state | scissor, draw |
| MSAA resolve and edge filter | framebuffers, filter program | blit or filter draw |
| Darkening | composite program, blending, depth and stencil state | scissor, mask bounds, tone, draw |

A caster with more than one round runs its rounds in step with the others: round 2 of every caster follows the fold of round 1 of every caster.

**Why the pixels are identical.** The [batching argument](SHADOW-BATCHING-20261208.md#why-the-pixels-are-identical) applies unchanged: every operation of a caster reads and writes only inside its own rectangle, and the rectangles of a group do not overlap. A caster's own operations keep their order, and that order is all its stencil counts and mask depend on. Each draw is the same draw with the same program, uniforms, geometry and state as before, so the same fragments are produced. The draw counter (`draws` in the frame log) counts the same draws as before.

## Receiver capture

[native_shadow_surfaces.c](../src/render/shadows/native_shadow_surfaces.c) `gp_native_shadow_surfaces_add_pair` receives every opaque world face as it is drawn. It unprojects the face's vertices from screen position and 1/w back to world space, then keeps the triangles that face upwards near a caster. The [CPU profile](DEVELOPMENT.md#shadow-cpu-split) put this at 0.58 ms of a 1.53 ms shadow frame. Two changes:

* **Two vertices at a time.** `unproject_all` performs `unproject`'s double-precision operations on two vertices at once with SSE2 (`divpd`, `mulpd`, `addpd`). Every lane does the same IEEE operations in the same order on the same operands, so every coordinate is bit-identical: correctly rounded division, multiplication and addition give one result whatever the register width. `2*d` is written `d+d`, which is exact in both forms. The range test `|p| <= 0x700000` uses an ordered comparison, which is false for NaN and infinity, as the scalar `isfinite` test is. It is compiled where the double maths is SSE2 (`__SSE2_MATH__`): x86-64, and the i686 build (`-march=pentium-m -mfpmath=sse`, [toolchain](../cmake/linux-i686.cmake)). Elsewhere, and for an odd last vertex, the scalar `unproject` runs.
* **A record only for kept triangles.** The triangle loop used to copy each candidate's points and screen values into its 208-byte record before testing it. It now computes the bounds, the caster test and the vertical test from the unprojected points in place, and writes the record only when the triangle is kept. The values and their order of computation are unchanged.

Receiver capture serves both shadow backends: the GPU stencil renderer and the CPU projector used on OpenGL 1.4–3.1 and on the ThinkPad T43.

## Diagnostics

`GP_SHADOW_BATCH=0` ([batching](SHADOW-BATCHING-20261208.md#settings-and-diagnostics)) still puts every caster in its own group, which also makes every phase run for one caster at a time: the pictures are the same. The fixture runs every configuration that way as well. There is no switch back to the earlier per-caster order, and none is needed: the pictures are identical, and `c4a762f` is the reference build for comparisons.

<a id="opengl-4-submission-prototype-rejected"></a>

## OpenGL 4 submission: prototype, rejected

The user asked for GPU shadow submission as an OpenGL 4.0 feature, with older systems keeping the earlier path. It was built, checked and measured on 10 December 2026. It drew the same pictures, but it was slower than phase-ordered submission. The user then rejected it, and its code was removed before the change was committed. The opt-in build (`9e149d2`, see [builds](#verification)) is kept in the development checkout under the local tag `archive/shadow-opengl4-20261210`. It is on no branch and is not published.

**Design.**
* The path needed an OpenGL 4.0 core context, `GL_ARB_viewport_array`, at least 16 viewports, and its programs to compile.
* A start-up scissor probe drew two rectangles through viewport indices 0 and 1 and checked them pixel by pixel against `glScissor`.
* Each caster's basis, origin, ceiling, mesh range, flat flag, mask bounds and tone were uploaded to a buffer texture. Every caster model's triangles went into a mesh atlas, and each receiver triangle's owner index into another buffer texture.
* The earlier shaders were turned into instanced versions by exact text edits. Every expression that decides coverage, depth or colour kept its text; only where its inputs came from changed.
* `gl_ViewportIndex` selected each caster's scissor rectangle, set with `glScissorArrayv`. One draw then covered up to 16 casters (the driver's viewport count) in the volume, blocker, clear, fold, mask-copy and filter phases.

**One driver-dependent difference, removed rather than accepted.** At first flat coverage and the darkening also went through a geometry stage. On Mesa llvmpipe, 29 pixels of the `many` fixture scene then changed at a shadow edge running through pixel centres (up to 91 steps). NVIDIA matched exactly. A bisection showed the darkening caused it, so both phases went back to the earlier programs, one caster at a time. After that every comparison was byte-identical.

**Context request.** The prototype also made `OpenGLVersion = auto` ask for an OpenGL 4.0 context first, because NVIDIA gives exactly the version asked for. That request was removed with the prototype: `auto` asks for 3.2 as before.

**Why it lost.** Phase-ordered submission already sets each phase's state once per group, so little per-caster work is left to remove. The OpenGL 4 path traded the remaining uniform and draw calls for buffer uploads, scissor-array updates and geometry-shader work. The measurements are below. A likely explanation, not measured separately, is that this exchange cost more than it saved.

## Verification

All checks used private homes, XDG directories, saves and INI copies, SDL dummy audio, and offscreen video. Nothing read or wrote `build/GPoliceNative.ini`.

**Builds.** Baseline: `c4a762f` (`performance-rewrite`), the players `f238bbb0…` (x86-64) and `f105dc47…` (i686). Prototype: this change with OpenGL 4 submission as the default and `auto` asking for a 4.0 context, players `07137edd…` (x86-64) and `a5875ce8…` (i686). Opt-in build: phase-ordered by default, OpenGL 4 behind `GP_SHADOW_SUBMIT=gpu`, `auto` asking for 3.2 again, players `1cb74e6b…` (x86-64) and `989b35ef…` (i686). Committed: the OpenGL 4 code removed, players `80be201e…` (x86-64) and `5573ac66…` (i686). The committed shadow code is the same phase-ordered and receiver-capture source the earlier builds ran by default or with `GP_SHADOW_SUBMIT=phase`. All were built with the bundled offline environment (SDK `c3353a5b…`) into private build directories; the x86-64 baseline rebuilt byte-identical to the committed `c4a762f` player.

**Pixel, depth/stencil and state comparisons, prototype** (`scripts/compare_shadow_batches.py`, the [batching fixture](SHADOW-BATCHING-20261208.md#byte-for-byte-comparison-with-stage-2): ten scenes, each compared as colour, depth/stencil and post-shadow OpenGL state). The prototype ran once with `GP_SHADOW_SUBMIT` unset (the OpenGL 4 path there) and once with `phase`, each run also repeating every configuration with `GP_SHADOW_BATCH=0`:

| GPU and build | Configurations | `gpu` | `phase` |
| --- | --- | --- | --- |
| NVIDIA GTX 1660 SUPER, driver 580.196.07, x86-64 | OpenGL 3.2: 0/2/4 samples × radii 0, 1, 6, 12, 17, 48, 512; OpenGL 3.1 (CPU projector): 0/2/4 × 0, 6 | 27 identical | 27 identical |
| Same, i686 | the same 27 | 27 identical | 27 identical (second run; see below) |
| Mesa 25.2.8 llvmpipe (LLVM 20.1.2), x86-64 | 0/4 samples (llvmpipe has no 2×) × the same radii; OpenGL 3.1 0/4 × 0, 6 | 18 identical | 18 identical |

The fixture's timing frames (`flat-cached`, `large-floor`, `sloped-changing`) also drew the same dark pixel counts. Under `OpenGLVersion=auto` NVIDIA gave the baseline a 3.2.0 context and the candidate a 4.0.0 one; llvmpipe gives 4.5 to both. The candidate's log confirmed `OpenGL 4 submission, 16 casters per draw` in every `gpu` run on NVIDIA and llvmpipe.

*The first i686 `phase` run* reported one difference: its `GP_SHADOW_BATCH=0` pass at 2 samples, radius 6, drew a different `many` scene (2,360 pixels), and at radius 17 the fixture's depth read-back failed. Both the baseline and the grouped candidate passes in that run were identical. A full rerun matched in all 27 configurations, and 12 repeats each of the baseline and candidate at 2 samples, radius 17, without grouping, all drew the same image. The cause is not known; it has not recurred. The first run is kept privately as `compare-nvidia32-phase-run1`.

**Unprojection.** `native-shadow-surfaces-test` now first compares the paired and scalar unprojection on 300 random cameras × 4,099 vertices, including zero, negative, tiny, huge, infinite and NaN 1/w and NaN or infinite positions: 1,229,700 vertices identical, 963,952 of them usable, on both x86-64 and i686.

**Unit tests.** With the committed players, `native-shadow-surfaces`, `vehicle-shadows`, `shadow-receivers`, `shadow-optimization`, and the GPU tests `native-shadow-stencil-test` and `native-shadow-live-test`, passed on both architectures. The prototype and the opt-in build passed the same tests on every submission path. On the prototype, the full x86-64 CTest suite passed 126 of 131 tests, the same 126 as the baseline. The other five fail on the baseline too: three need a `gp1/.venv` that this checkout does not have, and two are mouse-menu source checks whose expected values no longer match the source.

**Fixture CPU timing** (`shadow-gpu-benchmark` inside the comparison runs; CPU time to submit one frame's shadows, ms, mean of 90 frames, NVIDIA):

| Scene (36 casters) | Samples | x86-64 before | phase | OpenGL 4 | i686 before | phase | OpenGL 4 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `flat-cached`: flat ground, 10,000 receiver triangles | 0 | 0.72 | 0.55 | 0.57 | 0.85 | 0.72 | 0.78 |
| | 4 | 0.97 | 0.77 | 0.82 | 1.20 | 1.08 | 1.15 |
| `large-floor`: two large floor triangles | 0 | 0.14 | 0.07 | 0.11 | 0.17 | 0.09 | 0.15 |
| | 4 | 0.37 | 0.30 | 0.35 | 0.53 | 0.45 | 0.54 |
| `sloped-changing`: slopes, 10,000 receiver triangles | 0 | 1.26 | 0.81 | 0.90 | 1.67 | 1.23 | 1.47 |
| | 4 | 1.54 | 1.10 | 1.15 | 2.07 | 1.63 | 1.86 |

"Before" is the mean of the two baseline measurements (one in each comparison run). In the fixture, phase-ordered submission saves 0.07–0.45 ms, and the OpenGL 4 path is 0.02–0.24 ms *slower* than phase-ordered on the same GPU: its buffer uploads and per-chunk set-up cost more than the per-caster calls it removes, while flat coverage and darkening remain per caster.

<a id="final-players-verification"></a>

**Opt-in and committed players.** The fixture comparisons were repeated with both later builds, against the same baseline:

| GPU and build | Opt-in build, default | Opt-in build, OpenGL 4 | Committed players |
| --- | --- | --- | --- |
| NVIDIA, x86-64 | 27 identical (context 3.2.0) | 27 identical (context 4.0.0, by a test-only version switch) | 27 identical (context 3.2.0) |
| NVIDIA, i686 | 27 identical | 27 identical | 27 identical |
| Mesa llvmpipe, x86-64 | 18 identical (context 4.5) | 18 identical | 18 identical |

Each configuration again included the `GP_SHADOW_BATCH=0` pass and the timing frames.

**Screenshots.** [bench/shadow-capture-mission1.txt](../bench/shadow-capture-mission1.txt) (`bf4a4cce…`) flies the frame-rate route with three `capture` steps: `city-turn` and `city-ahead` in the city, `ground` low over a street. It ran on x86-64 at 1920 × 1080 with `--step-ms 7`, the soft INI `509808c9…` and the hard INI `8ba92993…`. Each player was compared with the screenshot baseline `69970347…` (`c4a762f` plus only the capture step):

| Player and path | Shadows | Differing pixels (city-turn, city-ahead, ground) | Outside the frame-rate counter |
| --- | --- | --- | ---: |
| Prototype `07137edd…`, OpenGL 4 | soft | 598, 1,379, 162 | 0 |
| Prototype, OpenGL 4 | hard | 918, 655, 370 | 0 |
| Prototype, `GP_SHADOW_SUBMIT=phase` | soft | 756, 599, 381 | 0 |
| Opt-in build `1cb74e6b…`, phase-ordered (default) | soft | 677, 1,678, 690 | 0 |

Every differing pixel lies inside the frame-rate counter at the top right (x 1696–1914, y 7–33), whose figure shows each run's real speed. Everything else, shadows included, is byte-identical. The game clock that the capture log prints differed by up to 2.1 s between runs (`city-turn` at 69,202 to 71,281 ms). The identical pictures show that the frames were nonetheless the same. The likely reason, untested, is that the logged clock includes loading time before the fixed step takes over. The committed players were not captured again: they run the same shadow source, and the fixture compares their pictures above. The captures are disc-derived and stay private in `.local/shadow-gpu-20261210/shots/`.

## In-game measurements

**Method.** Offscreen flights of [bench/shadow-mission1.txt](../bench/shadow-mission1.txt) (`cc7f777e…`) on the NVIDIA GeForce GTX 1660 SUPER (driver 580.196.07), 1920 × 1080, with a fixed 7 ms game-clock step (`--step-ms 7`) and the game on CPUs 3–5 and 9–11. With the fixed step every player reaches the same frames: the casters, groups and draws per frame below are identical across players. Each mode was flown baseline, candidate, candidate, baseline (`--repeats 1`); the figure is the mean of the two flights. Flight INIs: soft `509808c9…`, hard `8ba92993…`, off `a08a6520…`; PC OEM v1.19.2 snapshot `26102bf8…`; private HOME, XDG directories and saves; silent audio. Sections are those of the [shadow batching report](SHADOW-BATCHING-20261208.md#in-game-measurements): `city-turn` (33.7 casters a frame), `city-ahead` (29.0), `dive` (4.7), `ground` (1.0).

**Phase-ordered submission and receiver capture against `c4a762f`.** Players `f238bbb0…` → `07137edd…` (x86-64) and `f105dc47…` → `a5875ce8…` (i686), the prototype run with `GP_SHADOW_SUBMIT=phase`. FPS, before → after:

| Arch | Shadows | city-turn | city-ahead | dive | ground | city-turn p95 ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| x86-64 | soft | 128.2 → 135.5 (+5.7 %) | 101.5 → 105.4 (+3.9 %) | 378.8 → 384.1 (+1.4 %) | 569.5 → 567.2 (-0.4 %) | 11.18 → 10.39 |
| x86-64 | hard | 134.7 → 140.9 (+4.7 %) | 104.8 → 109.0 (+4.0 %) | 390.3 → 394.9 (+1.2 %) | 583.1 → 583.7 (+0.1 %) | 10.46 → 9.84 |
| x86-64 | off (control) | 164.0 → 164.5 (+0.3 %) | 124.8 → 125.2 (+0.3 %) | 487.4 → 484.3 (-0.6 %) | 734.0 → 733.8 (-0.0 %) | 8.42 → 8.40 |
| i686 | soft | 98.1 → 102.6 (+4.5 %) | 78.4 → 80.3 (+2.4 %) | 297.7 → 301.6 (+1.3 %) | 447.0 → 452.3 (+1.2 %) | 14.50 → 13.62 |
| i686 | hard | 101.6 → 104.9 (+3.3 %) | 79.9 → 81.5 (+2.0 %) | 300.3 → 304.2 (+1.3 %) | 455.5 → 458.2 (+0.6 %) | 13.78 → 13.13 |
| i686 | off (control) | 123.7 → 123.2 (-0.4 %) | 95.0 → 94.3 (-0.7 %) | 387.8 → 384.4 (-0.9 %) | 612.9 → 612.8 (-0.0 %) | 11.30 → 11.16 |

Every phase-ordered city flight was faster than every earlier-code city flight of the same mode and architecture. With shadows off the change moved the sections by less than 1 %, which bounds what a different build's code placement contributed here. The handoff warns that comparisons between x86-64 builds can carry a placement effect of a few per cent. The prototype asked for an OpenGL 4.0 context under `auto` and NVIDIA gave `4.0.0`; the earlier players got `3.2.0`. The later builds ask for 3.2 again, so they were flown once more: see [later builds](#final-players).

**OpenGL 4 against phase-ordered submission.** The same player both times (`07137edd…`, `a5875ce8…`), baseline `GP_SHADOW_SUBMIT=phase`, candidate the OpenGL 4 path (16 casters per draw), both in a 4.0 context. FPS, phase → OpenGL 4:

| Arch | Shadows | city-turn | city-ahead | dive | ground | city-turn p95 ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| x86-64 | soft | 138.2 → 137.7 (-0.3 %) | 107.1 → 106.9 (-0.2 %) | 392.3 → 389.5 (-0.7 %) | 574.3 → 570.9 (-0.6 %) | 10.08 → 10.14 |
| x86-64 | hard | 140.7 → 140.2 (-0.3 %) | 108.8 → 108.7 (-0.1 %) | 399.3 → 397.5 (-0.4 %) | 582.6 → 579.4 (-0.6 %) | 9.82 → 9.85 |
| i686 | soft | 103.1 → 102.1 (-1.0 %) | 80.5 → 80.0 (-0.6 %) | 300.3 → 297.0 (-1.1 %) | 450.6 → 445.0 (-1.2 %) | 13.48 → 13.65 |
| i686 | hard | 105.0 → 104.0 (-1.0 %) | 81.7 → 80.9 (-1.0 %) | 304.3 → 300.9 (-1.1 %) | 456.0 → 449.5 (-1.4 %) | 13.14 → 13.26 |

The OpenGL 4 path was slower in every section on both architectures, by 0.1–0.7 % on x86-64 and 0.6–1.4 % on i686. This matches the fixture, where it was 0.02–0.24 ms slower than phase-ordered submission. A likely reason, not measured separately: phase-ordered submission already sets each phase's state once per group, so what remains per caster is a few uniform and draw calls. The OpenGL 4 path trades those for buffer uploads and scissor-array updates per draw, and adds geometry-shader work on the GPU.

<a id="final-players"></a>

**Opt-in build against `c4a762f`.** `f238bbb0…` → `1cb74e6b…` (x86-64) and `f105dc47…` → `989b35ef…` (i686). Both sides ran in a 3.2.0 context, phase-ordered; soft and hard, one ABBA block each. FPS, before → after:

| Arch | Shadows | city-turn | city-ahead | dive | ground | city-turn p95 ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| x86-64 | soft | 131.5 → 136.3 (+3.6 %) | 102.8 → 106.5 (+3.6 %) | 384.1 → 392.8 (+2.3 %) | 574.2 → 575.0 (+0.1 %) | 10.86 → 10.22 |
| x86-64 | hard | 135.8 → 141.0 (+3.9 %) | 105.6 → 108.9 (+3.2 %) | 394.2 → 396.1 (+0.5 %) | 584.6 → 581.0 (-0.6 %) | 10.37 → 9.82 |
| i686 | soft | 100.7 → 104.5 (+3.8 %) | 79.1 → 81.6 (+3.2 %) | 296.4 → 303.9 (+2.5 %) | 450.1 → 455.9 (+1.3 %) | 14.08 → 13.27 |
| i686 | hard | 103.1 → 106.2 (+3.1 %) | 80.7 → 82.3 (+2.1 %) | 302.3 → 307.6 (+1.8 %) | 454.6 → 462.4 (+1.7 %) | 13.61 → 13.00 |

Every opt-in-build city flight was faster than every earlier-code city flight of the same mode and architecture. The city gains are 2.1–3.9 %. The prototype's phase-ordered run gave 2.0–5.7 % against the same players earlier the same morning. Most of the difference is in the baseline flights: x86-64 soft `city-turn` measured 128.2 FPS then and 131.5 FPS now, while the phase-ordered side measured 135.5 and 136.3. So the 4.0 context did not account for the earlier gain. The two runs together put the gain with shadows at about 3–5 % on x86-64 and 2–4 % on i686.

**Committed players against `c4a762f`.** `f238bbb0…` → `80be201e…` (x86-64) and `f105dc47…` → `5573ac66…` (i686), soft shadows only, one ABBA block each, 12:04–12:13 AEST (`matrix-committed`). FPS, before → after:

| Arch | Shadows | city-turn | city-ahead | dive | ground | city-turn p95 ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| x86-64 | soft | 129.6 → 135.8 (+4.8 %) | 100.7 → 105.3 (+4.5 %) | 376.6 → 388.4 (+3.1 %) | 569.6 → 574.0 (+0.8 %) | 10.96 → 10.34 |
| i686 | soft | 99.2 → 103.1 (+3.9 %) | 76.7 → 78.9 (+2.9 %) | 282.9 → 297.2 (+5.1 %) | 443.6 → 448.4 (+1.1 %) | 14.18 → 13.58 |

Again every new-code city flight was faster than every earlier-code city flight. The i686 `dive` figure rests on one slow baseline flight (275 and 290 FPS). The baseline flights ran slower than in the morning's runs (x86-64 `city-turn` 129.6 against 131.5 FPS), which accounts for part of the larger gain; three runs against the same baseline players now put the city gain with shadows at 3–5 % on x86-64 and 2–4 % on i686.

**Where the time went.** One profiled flight of each x86-64 player with hard shadows, using the private stack sampler (2 ms of CPU time a sample) over the same 4,573 city frames. The sampler slows the game, so the figures locate time and are not frame rates:

| Shadow stage (main-thread CPU, ms a city frame) | `c4a762f` `f238bbb0…` | Opt-in build `1cb74e6b…` | Change |
| --- | ---: | ---: | ---: |
| OpenGL submission, including the driver (`gp_render_shadow_stencil`) | 0.500 | 0.286 | −0.214 |
| Receiver capture (`gp_native_shadow_surfaces_add_pair`) | 0.591 | 0.515 | −0.076 |
| Receiver index and per-caster selection | 0.164 | 0.156 | −0.008 |
| Caster gathering | 0.084 | 0.068 | −0.016 |
| Other shadow code (live world, caster collection, animation) | 0.482 | 0.461 | −0.021 |
| Not shadows | 7.256 | 7.195 | −0.061 |
| Whole frame | 9.080 | 8.682 | −0.398 |

Phase ordering saved 0.21 ms a frame of OpenGL calls, within the 0.1–0.25 ms [estimate](DEVELOPMENT.md#shadow-cpu-split). The cheaper receiver capture saved 0.08 ms. Together, 0.29 ms matches the unprofiled flights' hard-shadow city frames, which fell from 7.36 to 7.09 ms (`city-turn`) and from 9.47 to 9.18 ms (`city-ahead`).

## How the optimisation rule was met

The [optimisation rule](DEVELOPMENT.md#optimisation-rule):

1. **Same pictures.** Every comparison above is byte-identical: zero 8-bit steps, against a bound of one.
2. **Every system.** Phase-ordered submission runs on every system that draws GPU stencil shadows, and receiver capture on every renderer with enhanced shadows. The paired unprojection runs wherever the double maths is SSE2, which includes the i686 build for the Pentium M. There is no reduced-quality path, and nothing is greyed out, because no effect changed.
3. **General gain.** Phase-ordered submission removes state changes that every driver charges for, and receiver capture does less arithmetic and memory work on every CPU. Both architectures gained in every city section ([in-game measurements](#in-game-measurements)). The ThinkPad T43 was not measured: T43 testing is deferred.

The OpenGL 4 prototype would have failed point 3: it was slower than phase-ordered submission everywhere it was measured. Its one driver-dependent difference (llvmpipe, 29 edge pixels) had already been removed, not accepted.

## Limitations

* Only NVIDIA (proprietary driver) and Mesa llvmpipe were checked. AMD and Intel drivers, Windows and the T43 were not.
* A build with fused multiply-add enabled (for example `-march=haswell`) could contract the scalar unprojection but not the paired one, so even and odd vertices could round differently from each other. The project's builds do not enable FMA. `native-shadow-surfaces-test` would report it.
* The fixture compares ten synthetic scenes. In game, screenshots were compared at three moments of one flight, on x86-64 only.
* The in-game figures come from one ABBA block per mode and architecture on one workstation. The two runs against the same baseline players differed by up to 2 percentage points in the city sections.

## Reproduction

The private kit is in `gp1/.local/shadow-gpu-20261210/` of the main checkout: `build.sh` (offline-environment build of one target list), `ctest-work.sh` (CTest with the workspace mapped to the build's `/work` path), the profile helpers and the results. Players were built into `.local/shadow-gpu-builds/` (`base-*` from `c4a762f`, `proto-*` from the prototype, `final-*` first as the opt-in build and then as committed, `basecap-64` from `c4a762f` plus only the screenshot step of [bench_input.c](../src/bench_input.c)). `final-flights.sh` repeats the opt-in build's flights, profiles and screenshot, and `committed-checks.sh` the committed players' comparisons and flights. From `gp1`:

```sh
python3 -B scripts/compare_shadow_batches.py .local/NEW-DIR --baseline BEFORE-BUILD-DIR --candidate AFTER-BUILD-DIR
python3 -B scripts/compare_shadow_batches.py .local/NEW-DIR --lib-path ../.local/toolchain/sysroot/usr/lib/i386-linux-gnu \
    --lib-path ../.local/toolchain/sysroot/usr/lib/i386-linux-gnu/pulseaudio --baseline … --candidate …
python3 -B scripts/compare_shadow_batches.py .local/NEW-DIR --vendor mesa --samples 0 4 --baseline … --candidate …
```

`--candidate-env KEY=VALUE` (new, repeatable) passes a developer switch to the candidate's runs only and is recorded as `candidate_env` in `comparison.json`. The prototype was compared with `--candidate-env GP_SHADOW_SUBMIT=gpu` and `=phase`; those switches no longer exist.

**Screenshots** use the new `capture NAME` route step ([route script (reference)](HISTORICAL-REFERENCES.md#ref-632ea80c0efc)) and [bench/shadow-capture-mission1.txt](../bench/shadow-capture-mission1.txt):

```sh
python3 -B scripts/bench_shadows.py run .local/NEW-DIR --binary PLAYER --bits 64 --mode soft \
    --route bench/shadow-capture-mission1.txt --step-ms 7 --cpus 3-5,9-11 --env GP_BENCH_CAPTURE_DIR=/absolute/private/dir
```

With the fixed game clock every player reaches the same frames, so the captures can be compared byte for byte. Set `--ini Overlay.ShowFPS=false` to leave out the frame-rate counter, which shows each run's real speed. Captures are disc-derived images: keep them under `.local`.
