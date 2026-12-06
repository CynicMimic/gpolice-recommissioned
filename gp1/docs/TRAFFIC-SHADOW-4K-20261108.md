# Traffic, vehicle shadows and haze at 4K on Mint — 8 November 2026

The benchmarks use the local Ryzen 5 3600, GTX 1660 SUPER and NVIDIA 580.178.04. Both executables ran the opening of Mission 4 at 3840 × 2160 through offscreen EGL with V-Sync off. The release uses the requested modern gamepad layout and PAL gunship movement. The production changes are confined to CPU polygon preparation, OpenGL draw submission and vehicle shadow rendering. [Raw measurements (public measurements)](measurements/traffic-shadow-4k-20261108.json) · [Original preset benchmark](GRAPHICS-PRESET-PERFORMANCE-20261107.md)

## Timed flight at full traffic density

Each average is total completed frames divided by elapsed wall time over three 2.5-second forward-flight windows. The city is busiest in the first window. The other two approach an obstruction. The fresh before and after trials used the same controller-independent route, the same benchmark source and the actual preset resolver. P95 is the 95th-percentile frame time. Inside each run the fixed view holds time and XYZ constant. Separate launches can freeze at slightly different heights and show different traffic. Treat the percentage as an observed route result.

| Preset | 7 Nov FPS | Fresh before FPS | After FPS | Change | First city window, FPS before → after | P95 ms before → after |
|---|---:|---:|---:|---:|---:|---:|
| Original | 145.2 | 144.8 | 162.9 | +12.6% | 126.5 → 147.4 | 8.73 → 7.44 |
| Low | 125.9 | 127.7 | 141.9 | +11.1% | 116.8 → 127.1 | 9.69 → 8.87 |
| Medium | 94.0 | 103.4 | 104.4 | +0.9% | 83.3 → 85.1 | 13.32 → 13.09 |
| High | 86.0 | 85.7 | 102.0 | +19.1% | 69.8 → 81.0 | 15.88 → 13.57 |
| Extreme | 92.9 | 93.5 | 102.2 | +9.3% | 73.9 → 81.2 | 15.13 → 13.58 |
| Saved Custom | 85.9 | 83.5 | 98.9 | +18.5% | 65.1 → 76.1 | 17.10 → 14.45 |

## Haze measured separately

This trial selected **Off, Original, Atmospheric, Atmospheric, Original, Off** with the graphics menu apply path on every named preset and build. Each setting was warmed for 0.5 seconds, then measured for 2.5 seconds. The table shows mean full-frame milliseconds before → after. The last column subtracts Off from Atmospheric on the optimized build. Each pair in that column uses the same frozen scene. A separate GPU timer measures the opaque rendering pass below.

| Preset | Haze Off, ms | Original haze, ms | Atmospheric haze, ms | Atmospheric minus Off after, ms |
|---|---:|---:|---:|---:|
| Original | 7.87 → 7.00 | 7.83 → 7.06 | 7.87 → 7.03 | +0.03 |
| Low | 8.97 → 8.41 | 9.02 → 8.49 | 9.19 → 8.47 | +0.06 |
| Medium | 13.86 → 13.45 | 14.06 → 13.41 | 13.96 → 13.55 | +0.09 |
| High | 16.53 → 14.36 | 16.37 → 14.48 | 16.52 → 14.41 | +0.05 |
| Extreme | 15.34 → 14.43 | 15.33 → 14.29 | 15.37 → 14.36 | -0.07 |

Off removes the haze colour contribution. The radial draw-distance fade and common world-depth work still run. Original uses the OEM colour path. Atmospheric uses the dome colour and height-dependent density. Changing the setting measures the incremental cost over that shared work. Small signed differences fluctuate between windows. Results are specific to this dome, view and preserved Further scale (1%). The JSON includes individual times and frame counts. [Haze implementation](../src/render/native_haze.c)

### GPU time inside the opaque haze pass

A separate test executable issued OpenGL timer queries after pending opaque geometry had flushed and CPU coverage preparation had completed. Queries enclose the GPU upload and draw of eligible opaque coverage, including the common radial fade. The regular FPS runs used no blocking query reads. These timings exclude OEM colouring before the pass and haze shading during transparent draws. Each entry averages two 1.8-second fixed-view windows. The query logs checked the actual OEM-mode flag and dome density for each mode.

| Preset | GPU ms, Off | GPU ms, Original | GPU ms, Atmospheric |
|---|---:|---:|---:|
| Original | 0.449 | 0.518 | 0.542 |
| Low | 0.315 | 0.315 | 0.315 |
| Medium | 0.374 | 0.374 | 0.374 |
| High | 0.471 | 0.473 | 0.517 |
| Extreme | 0.522 | 0.512 | 0.532 |

## Traffic and shadow workload

At High density, the original engine spawns, updates and renders more vehicles. Their faces require guest geometry decoding, material selection and GPU draw submissions. Sufficiently high shadow tiers also collect vehicle casters and resolve their visible receiver samples. The source changes leave the budgets, collision simulation, vehicles, mesh detail and draw distances intact. The private Low-traffic variants below are diagnostic comparisons only. They use the same traffic settings as the original November 7 experiment. [Traffic implementation](TRAFFIC-DENSITY-20261106.md) · [Shadow implementation](SHADOWS.md)

The call-count probe wrapped selected OpenGL entry points in a separate process and counted them between the fixed-window GPU fences for High. These launches provide operation counts. They are excluded from the FPS tables.

| Per-frame operations in the fixed High scene | Before | After |
|---|---:|---:|
| Uniform updates | 25,207 | 1,320 |
| BindTexture calls | 6,246 | 3,345 |
| DrawBuffers calls | 3,157 | 48 |
| Depth, blend and other state calls | 16,448 | 769 |
| DrawArrays + DrawElements | 3,231 | 3,227 |

High density retains the original caps of 120 ambient ground and 120 ambient air vehicles plus 400 shared collision slots. Actual visible vehicle counts vary. Adjacent draws often share a material, so skipping identical OpenGL calls reduces work for the city as well as the traffic. Draw count itself varies across separate launches. The following rates divide uniform updates by the observed draw counts.

- Before averaged 7.80 uniform updates per draw.

- After averaged 0.41 uniform updates per draw.

## Repeat of the original setting-by-setting benchmark

The profiled matrices below use the original November 7 cases, warmups, timing windows and separate fresh-load variants. Timing during profiling is reported separately from the unprofiled flight above. In each cell, a positive number is milliseconds per frame recovered by lowering one setting. The arrows compare the previous published matrix with the optimized one. Rows across builds can include scene and scheduling variation. Within a fixed-view sweep, each option is compared with interpolated bracketing controls. Two shuffled repeats are retained in the evidence, together with their noise floors.

| Preset | Shadows off | AA off | Bloom off | Nearest texture filter | Near view | Haze off | Lensflare off |
|---|---:|---:|---:|---:|---:|---:|---:|
| Original | +0.40 → -0.04 | — | — | — | +0.70 → +0.01 | +0.38 → +0.01 | -0.76 → -0.06 |
| Low | +0.96 → +0.77 | -0.15 → +0.11 | — | -0.07 → +0.06 | +0.25 → -0.00 | -0.09 → -0.04 | +0.21 → +0.06 |
| Medium | +1.85 → +1.63 | +0.10 → +0.13 | -0.14 → +0.30 | -1.15 → -0.12 | -0.02 → -0.14 | +0.05 → -0.11 | +0.02 → -0.02 |
| High | +1.84 → +2.55 | +0.57 → +0.23 | +0.50 → +0.77 | -0.01 → -0.39 | +0.36 → +0.19 | +0.47 → -0.01 | +0.44 → -0.09 |
| Extreme | +2.44 → +2.20 | +0.52 → -0.19 | -0.11 → +0.41 | +0.26 → -0.10 | +0.34 → -0.29 | +0.26 → +0.02 | +0.08 → -0.15 |

The noise threshold in the optimized fixed-view sweep was 0.15, 0.17, 0.27, 0.29, 0.28 ms per frame from Original through Extreme. The source traffic caps and shadow tiers stayed constant. The controlled fixtures and instrumented counts below identify the work saved within the renderer.

Settings that improved both fixed-view repeats beyond that preset’s noise threshold are listed in order of time saved.

- **Original** — all measured settings were within the threshold in at least one repeat.

- **Low** — shadows (0.77 ms).

- **Medium** — shadows (1.63 ms).

- **High** — shadows (2.55 ms), bloom (0.77 ms).

- **Extreme** — shadows (2.20 ms), bloom (0.41 ms).

Cold options reload each mission with only the requested variant applied. Animation also has a live timing row in the raw matrix. Reload deltas come from one fresh route each. Lower traffic can change visibility, so a gain here includes simulation and rendering together.

| Preset | High → Low traffic savings, ms | Extreme → Low animation savings, ms | HD → Original HUD savings, ms |
|---|---:|---:|---:|
| Original | +1.21 → +0.60 | +0.33 → +0.24 | — |
| Low | +1.91 → +0.72 | +1.41 → -0.24 | +1.23 → +0.05 |
| Medium | +0.75 → +0.69 | +0.04 → -0.03 | -0.17 → +0.28 |
| High | +2.70 → +0.94 | +1.32 → -0.33 | +1.69 → -0.41 |
| Extreme | +2.32 → +1.40 | +1.30 → +0.28 | +0.62 → +0.17 |

## Shadow image equality and controlled shadow timing

The retained old benchmark and the rebuilt 36-caster fixture produced identical 1280 × 960 RGB images for all twelve combinations of flat or changing sloped receivers, hard or six-pixel feathered shadows, and single-sample, 2× MSAA or 4× MSAA. The large-floor fixture uses a single flat quad spanning the test area, where the previous receiver-based scissor does disproportionate work. Each table entry is the average of two 90-frame timings in before/after/after/before order. A readback fence includes GPU completion. Raw images and per-run hashes remain on the SSD. This verifies the tested frames and complements the project’s depth, owner, overlap and edge regressions.

| Large floor at 1280 × 960 | Sampling | Shadow work before, ms | After, ms |
|---|---:|---:|---:|
| Hard | 1× | 0.672 | 0.455 |
| Hard | 4× | 1.427 | 0.489 |
| Feathered | 1× | 2.117 | 1.493 |
| Feathered | 4× | 4.580 | 2.282 |

On the changing sloped receiver with 36 casters and hard shadows, the individual before/after runs measured 2.06 → 1.86 ms, 2.14 → 2.07 ms, 2.30 → 2.29 ms at single-sample, 2× and 4× MSAA. Each timing covers 90 complete shadow submissions. Small differences in these single pairs are sensitive to run-to-run variation.

### Shadow work observed in the 4K Mission 4 scene

In the first optimization, the shadow scissor tightened only for exactly flat receivers. The frozen High and Extreme trials had mixed-height receiver lists, so that change alone could not explain their flight gains. The final implementation also resets the seven stencil count bits within the existing union or subtraction pass. Every affected batch avoids one masked stencil clear. The diagnostic executable counted the actual batches and calculated the old and new physical scissor areas for each identical caster submission while gathering the haze queries. The reduction is the sum of rectangular pixel areas over all six windows, before occlusion or stencil tests. It measures the region submitted to the GPU. Actual shader invocations and frame time depend on coverage, depth and MSAA. Exactly horizontal surfaces are eligible for the tighter bound. The other receivers use their original areas.

| Preset | Caster submissions | Exactly flat | Tightened | Scissor area saved | Clears avoided per frame |
|---|---:|---:|---:|---:|---:|
| Original | 0 | 0 | 0 | — | 0.0 |
| Low | 0 | 0 | 0 | — | 0.0 |
| Medium | 0 | 0 | 0 | — | 0.0 |
| High | 15,202 | 0 | 0 | 0.0% | 44.0 |
| Extreme | 19,865 | 0 | 0 | 0.0% | 58.0 |

On Low and Medium these frozen samples recorded zero enhanced stencil submissions. With enhanced shadows enabled, the engine still reconstructs visible receiving surfaces, builds their spatial index and checks candidate casters. The whole-frame shadow setting comparison includes that preparation. The controlled shadow timings below use views with visible shadow pixels.

### Switching shadow implementations within one frozen 4K scene

An independent test executable selected the original or optimized shadow implementation across six windows in one mission process per preset, with the same renderer, vehicles, receiver geometry and frozen simulation. It measured the vehicle-shadow submission on the GPU timeline after a fence completed previously submitted opaque work. Each mode had three two-second windows. One additional frame in each window captured the full RGBA world immediately before and after vehicle shadows, ahead of haze, effects and the HUD. Readback frames are excluded from timing.

| Preset | Old shadow pass, ms | New shadow pass, ms | GPU time saved | Shadowed pixels per image | Old/new pixel comparison |
|---|---:|---:|---:|---:|---|
| High | 0.562 | 0.427 | +24.0% | 9884 | 9/9 matching input pairs had identical output |
| Extreme | 0.185 | 0.174 | +5.5% | 4120 | 9/9 matching input pairs had identical output |

## Release, verification and rollback

The before ELF is `46841de8c7ee2727fcdc6e9e4eacf7a512f418447a32124a940c2fd2faa8fd7d`. The optimized ELF is `f51e704fdc2c1b1e4737c08e8e8ae3c3a4166d446e35c10d62adf2f41678df53`. All 123 registered tests passed in 32.40 seconds on headless NVIDIA EGL with the project’s isolated audio setup. All 13 live save files and the live INI matched their pre-run hashes. The X11 launcher preflight selected the optimized release and normal system audio. Automated missions used copies and a private stereo sink. No full campaign, compositor timing or other GPUs were measured.

The per-face change is commit `fa59d16`, the flat bounds are `fb3605c`, the large-floor fixture is `0c351c0` and the mixed-height stencil change is `778eaf3`. The first iteration and its independent runs remain in the ignored `flat-only-checkpoint/` directory beneath the raw records. The first GL counter attempt had a space-delimited preload path and supplied no counters. The verified counter runs loaded the library by a relative path and produced the per-frame data above.

The active development tree and application entry remain on the same paths. Full logs, CSVs, screenshot hashes, probe sources, measurement scripts and the pre-change ELF are in `local/traffic-shadow-20261108/`. To restore the previous release immediately, close the game, copy `local/traffic-shadow-20261108/before-native` over `build/gpolice-native` and retain the current INI and saves. For a source rollback revert `778eaf3`, `fb3605c` and `fa59d16` in that order and rebuild with `cmake --build build`. The optional `large-floor` argument to `shadow-gpu-benchmark gpu 4 large-floor` reproduces the targeted workload.
