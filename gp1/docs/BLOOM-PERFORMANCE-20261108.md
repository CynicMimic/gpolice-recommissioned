# Bloom cost at 4K on High and Extreme — 8 November 2026

**Status.** The sparse interface filter was reverted in `6f901f7`. The “original” and “before” columns identify the renderer installed again on Mint. [Rollback verification](#rollback-verification)

At 3840 × 2160, a cockpit instrument near each corner made the original renderer filter almost the entire HUD layer. The GPU still had to sample and blend the empty space between them. In the Mission 4 opening, the outer HUD rectangle occupied 7,726,314 of 8,294,400 pixels. Applying HUD bloom changed 210,771 pixels on High and 213,291 on Extreme. World lights covered a much larger area. The experimental renderer kept the original single rectangle for the world and filtered smaller, disjoint regions around HUD and menu emitters. [Implementation and source ownership](SELECTIVE-BLOOM.md) · [Window timings, image hashes and route measurements (public measurements)](measurements/bloom-performance-20261108.json)

## GPU time per frame

The High and Extreme presets both used bloom strength 70 and full traffic density. High used 2× multisample antialiasing and Extreme used 4×. The driver resolved each layer’s multisampled emission into one texture. It then ran two half-resolution blur passes and blended the result into the full-resolution colour image. These timings start immediately before the emission resolve and end after the blend. Scene geometry submission, writing the emission attachment during ordinary draws, and presentation are outside the interval.

| Preset | Layer | Resolve, ms | Horizontal blur, ms | Vertical blur, ms | Additive blend, ms | Total, ms |
|---|---|---:|---:|---:|---:|---:|
| High | World | 0.221 → 0.240 | 0.084 → 0.087 | 0.081 → 0.083 | 0.167 → 0.172 | 0.553 → 0.582 |
| High | HUD | 0.152 → 0.174 | 0.080 → 0.054 | 0.077 → 0.050 | 0.150 → 0.097 | 0.459 → 0.376 |
| Extreme | World | 0.201 → 0.211 | 0.086 → 0.086 | 0.083 → 0.083 | 0.181 → 0.182 | 0.551 → 0.562 |
| Extreme | HUD | 0.160 → 0.150 | 0.078 → 0.051 | 0.075 → 0.048 | 0.148 → 0.094 | 0.461 → 0.343 |

| 4K preset | Both layers before | Both layers after | Time saved | HUD time saved | Fixed-view full-frame time before → after |
|---|---:|---:|---:|---:|---:|
| High | 1.012 ms | 0.958 ms | 0.054 ms (5.4%) | 18.2% | 15.390 → 15.403 ms |
| Extreme | 1.012 ms | 0.904 ms | 0.108 ms (10.7%) | 25.7% | 15.791 → 15.648 ms |

The HUD’s two filters and its blend together fell from about 0.30 to 0.20 ms on High and from 0.30 to 0.19 ms on Extreme. The world pass follows its original GPU path. Its measured variation, and the variation in resolve time, are included in the totals. The full-frame window ranges overlap on both presets. The earlier setting-toggle sweep also included the cost of producing the emission attachment and work elsewhere in the frame. [Earlier bloom, shadow and haze comparisons](TRAFFIC-SHADOW-4K-20261108.md)

## Forward flight

The release renderer and its predecessor were each linked to the same private input driver without the GPU timers or pixel-comparison code. Each fresh Mission 4 launch ran the established three 2.5-second forward-flight windows. The first traverses the busy opening and the others approach an obstruction. The driver checked scene dimensions, advancing simulation and forward displacement. Average FPS uses total completed frames divided by elapsed time. P95 is the 95th percentile of the recorded individual frame times.

The second round reversed the original/optimized launch order. The pooled FPS and P95 each cover six flight windows per renderer and preset.

| 4K preset | Round 1 FPS before → after | Round 2 FPS before → after | Pooled FPS before → after | Pooled P95 frame before → after |
|---|---:|---:|---:|---:|
| High | 95.49 → 92.31 | 95.62 → 95.42 | 95.55 → 93.86 | 14.99 → 15.36 ms |
| Extreme | 94.26 → 97.16 | 97.73 → 94.54 | 95.99 → 95.84 | 14.94 → 14.99 ms |

Pooling both rounds, High averaged 1.69 FPS lower and Extreme averaged 0.15 FPS lower with the change. The three filter and blend stages cost less GPU time on both presets, but neither preset showed a pooled flight FPS gain. Traffic motion and spawn height varied between launches. Only the fixed-position comparison held the scene and simulation clock constant. The flight samples also include CPU work and variation in the rest of the scene.

## Experiments and image checks

GPU queries bracketed four stages in alternate original and optimized windows on the same frozen camera. The sequence was original, optimized, optimized, original, optimized, original. Each window had a 0.5-second warm-up and 2.4 seconds of sampling. Each stage entry is the arithmetic mean of three window means. Independent wall-clock windows omitted the queries and readbacks. All runs used Linux Mint 22.2, a Ryzen 5 3600, a GTX 1660 SUPER, NVIDIA 580.178.04, private SDL offscreen EGL, V-Sync off and hardware-free private audio. The gameplay harness used fresh copies of the INI and saves and disabled physical controller input in those copies.

Splitting the HUD resolve into several small blits increased resolve time from 0.149 to 0.215 ms on High and 0.158 to 0.206 ms on Extreme. Subdividing the world pass, simplifying the shader and tracking prior clear bounds also failed to give a consistent additional benefit. The experimental renderer retained a single full-size resolve per layer, fully cleared its work images and ran the original fragment shader.

For the 4K image comparisons, the harness saved the exact multisample scene colour, ran the new compositor, restored the input, then ran the previous compositor against the same emission. It compared every resolved RGBA pixel at both the world and HUD boundaries. Two captures were taken at the spawn, one during forward flight and one after freezing farther along the route. All 16 comparisons matched, covering 132,710,400 pixels. Both presets had visible world and HUD contributions during flight. At the last position the world pass changed zero pixels, while the HUD still contributed over 240,000. The evidence records the input and both output hashes for each layer.

The production GPU fixture used the 15 owned source fixtures, menu and analytic HUD draws, focus and toggle handling, masks, smoke attenuation and occlusion. A 901 × 601 drawable exercised odd dimensions, fitted menus, edge crossings, moving instruments and empty space between bright emitters. Each reference frame was compared with its optimized equivalent. All 500 streamed and 500 direct readbacks matched byte-for-byte, including 96 odd-size readbacks. The fixture ran with AA off, 2× MSAA, 4× MSAA and SMAA. All 123 registered regressions passed in 32.70 seconds. Live INI and all 13 save-file hashes matched their pre-test values. The X11 launcher check selected the rebuilt executable with system audio.

## Reproduction and rollback

The active source is under `project/native-recomp`. Build it with `cmake --build build`. Run `scripts/test_headless_egl.py FRESH_DIRECTORY --egl-vendor /usr/share/glvnd/egl_vendor.d/10_nvidia.json` for registered tests. At the experimental checkpoint, the expanded `build/bloom-pixels-test` also accepted `GP_BLOOM_AUDIT_FIXTURES` pointing to the owned fixture file while using the same private offscreen environment. The local research directory `local/bloom-perf-20261108` contains the original binary and compositor, query and image-comparison harness, case definitions, private audio topology, logs, per-window timings and fixture hash lists. The final fixed-view runs are in `final/` and the accepted flight runs are in `route-final/` and `route-repeat/`. An early flight wrapper in `flight/` exited before mission loading because it was linked outside the asset discovery directory. The accepted wrappers were linked beside the game in `build/`.

## Rollback verification

Revert `6f901f7` restored the implementation and test sources from `32ebc82`. After `cmake --build build`, a byte comparison of `build/gpolice-native` and the archived `local/bloom-perf-20261108/before-native` succeeded. Both have SHA-256 `f51e704fdc2c1b1e4737c08e8e8ae3c3a4166d446e35c10d62adf2f41678df53`. The bloom experiment remains available in commit `588acd7` and the measured evidence in `61ae77b`.

The freshly rebuilt release passed all 123 registered regressions in 32.60 seconds using offscreen NVIDIA EGL and hardware-free private audio. The Applications launcher prerequisite check selected this binary with X11 and system audio. Hashes of the live INI and all 13 save and control files matched their pre-rollback values. The local build log, test report, launcher check and preservation hashes are under `local/bloom-perf-20261108/rollback/`.
