# Why G-Police runs slower than Weapons of Justice, and what would have to be rewritten · 9 December 2026

The user asked for the research tools to be updated, then for a deep dive into both games' code to assess what would have to be rewritten to bring G-Police's frame rate closer to Weapons of Justice's. This guide is that assessment. Nothing in either game changed. No source file under `src/`, `native/` or `tests/` was edited, and nothing was installed. Any rewrite is a separate decision for the user, under the shared [optimisation and graphics-feature rule](DEVELOPMENT.md#optimisation-rule).

**The answer in one paragraph.** *(Corrected 10 December 2026: every WOJ flight below ran without vehicle shadows, so the city gap with both games' shipped shadows is about 1.9–3.4 times on x86-64 and 1.8–2.8 on i686, not 3–5. See [WOJ flights without shadows](#woj-flights-without-shadows).)* The two games run at about the same speed everywhere except in the city. On the workstation, G-Police (GP1) is 3–5 times slower than Weapons of Justice (WOJ) with each game's shipped settings, and 5–8 times slower when both are compared without WOJ's GPU wait. On the ThinkPad T43, GP1's city frame takes about 38 ms against WOJ's 50–60 FPS. The two cities have similar numbers of triangles. GP1 pays about **1.85 µs of CPU time per face** on x86-64, 2.7 µs on i686 and about 19.5 µs on the T43. WOJ pays about **0.01 µs per triangle** plus about 1 µs per draw call. GP1 still runs the original 1997 software pipeline: recompiled code transforms, lights, projects and clips every vertex in fixed-point arithmetic and writes screen-space face packets into guest memory. The port's bridge then reads each packet back, decodes it, resolves its material and submits it. WOJ keeps its meshes on the GPU and sends one matrix per object. Faster exact code cannot close that gap. The best exact rewrite, a native world pipeline (option C completed plus three additions), would roughly halve GP1's city frame. WOJ would then still be 1.7–2.8 times faster at shipped settings. Only moving the world geometry to the GPU, as WOJ does, would bring GP1 in line. That cannot reproduce the original's integer projection pixel for pixel, so under the rule it needs the user's decision. Recommended now: the small exact first stage (Rewrite 1 below), measured on the T43. Then the user decides between the exact pipeline and GPU-resident geometry.

*(11 December 2026: measured again at 1080p and 4K with the installed players, from maximum settings down, beside WOJ flown the same day with matched settings: [frame rate at 1080p and 4K](FRAMERATE-4K-1080P-20261211.md). With both games' shadows on, WOJ's city is 2.2–5.1 times faster at 1080p and 1.0–2.9 times at 4K. At maximum settings about two-thirds of GP1's city CPU frame is the port's own per-packet bridge and draw work. The conclusion here stands for 1080p. At 4K, where WOJ is GPU-bound, an exact pipeline plus cheaper GPU effects would come close.)*

Related documents: [native model path assessment (stage 4)](NATIVE-MODEL-PATH-ASSESSMENT-20261209.md), corrected here in one respect (see [Corrections](#corrections-to-earlier-figures)); [structural options A–D (reference)](HISTORICAL-REFERENCES.md#ref-47c6b2d707ec); [repeatable benchmark flights](BENCH-DETERMINISM-20261209.md); [frame parts (reference)](HISTORICAL-REFERENCES.md#ref-7fc54c97a68b); WOJ's [frame-rate guide (reference)](HISTORICAL-REFERENCES.md#ref-e4d8b1b5921a) and [T43 guide (reference)](HISTORICAL-REFERENCES.md#ref-c52c9c4fb403); Claude's [code-size and incremental replacement brief (reference)](HISTORICAL-REFERENCES.md#ref-d76e8724ef0c). Evidence: [framerate-gap-20261209.json (reference)](HISTORICAL-REFERENCES.md#ref-2e7dfc411aef).

## Contents

- [Research tools updated](#research-tools-updated)
- [The measured gap](#the-measured-gap)
- [Why the two games differ](#why-the-two-games-differ)
- [Where a GP1 city frame goes](#where-a-gp1-city-frame-goes)
- [Corrections to earlier figures](#corrections-to-earlier-figures)
- [What would have to be rewritten](#what-would-have-to-be-rewritten)
- [What does not need rewriting](#what-does-not-need-rewriting)
- [Recommended order and decision points](#recommended-order-and-decision-points)
- [A separate lead in Weapons of Justice](#a-separate-lead-in-weapons-of-justice)
- [Reproduction and limits](#reproduction-and-limits)

## Research tools updated

`source tools/research-env.sh` (from the shared root) now selects **REA 7.0.0** (`rea-agents` 7.0.0, installed 9 December 2026 under `.local/research/tools/rea-7.0.0`) with **Ghidra 12.2**, Temurin JDK 25.0.5.1+2 and Node 24.22.3. Ghidra 12.2 (published 22 October 2026, `ghidra_12.2_PUBLIC_20261016.zip`) was already installed and is still the newest Ghidra release, so only REA changed. `source tools/research-env.sh rea-6.10.1` selects the previous set, and `historical` still selects the dated nexus-env set (REA 6.4.0, Ghidra 12.1.4, JDK 21). Evidence recorded with an older REA should be repeated with that version. `rea doctor` reports Ghidra healthy. The optional Frida binding is unbuilt, as it was in 6.10.1.

REA 7.0.0 changes delivery. Commands that have a detail selector may return a summary when the full result is larger than 32 KiB. Pass `--detail complete` for the complete inline Evidence. Commands without a selector, such as `inspect-native-instruction`, reject `--detail`.

Two REA queries were made against the PC OEM `GPOLICE.EXE` (SHA-256 `7bfd6236…`). Their Evidence IDs and the adaptation are in the [evidence file (reference)](HISTORICAL-REFERENCES.md#ref-2e7dfc411aef):

* `decompile 0x4875b8 --detail complete` (the model transform) succeeded: `ev_fafa5812…`.
* `inspect-native-instruction 0x4a1cb4` (texture registration) returned `not-in-listing`: `ev_e35ebd40…`. Ghidra's auto-analysis never reaches that routine, because the original calls it only through the engine's function table. `493D28` stores it at `525600`. The callers therefore came from the lifted listing instead: indirect calls at `492FEC` (in `492D0C`, one of the routines that apply the gamma table to texture palettes, [graphics options](GRAPHICS-OPTIONS.md#gamma-and-bloom-repair)) and at `4D4FE6` and `4D502C` (in `4D4EF0`, which on a static reading walks a model's textured faces and their animation frames). The texture-trace flight below showed that this path does not run every frame in the city, so who calls it does not affect the frame rate.

## The measured gap

### Workstation

Paired flights on 9 December 2026, 09:00–09:15 AEST. Ryzen 5 3600 pinned to cores 3–5 and 9–11, GTX 1660 SUPER, NVIDIA 580.196.07, 1920 × 1080, offscreen, silent audio, private HOME and configuration.

* **GP1:** route [`bench/t43-mission1.txt`](../bench/t43-mission1.txt), which waits for the city before timing. Shipped graphics with `Shadows.Setting = 5`, hard edges (`bench_shadows.py run --mode hard`): Further, Full detail, sharp ground, Extreme animated textures, SMAA, high traffic.
* **WOJ:** Back on Patrol with its shipped `GPoliceWOJ.ini` (Further, Full detail, shadows 5 hard, SMAA, bloom, Remastered blur, high traffic) and the recorded T43 patrol pad. Sections are the same field ranges as the T43 summaries.

WOJ ships with `FrameQueue = 1`, which waits for the GPU to finish each frame to keep input latency low. GP1 has no such wait. Both columns are shown: the first is what each game's player gets, the second compares CPU throughput like for like.

**x86-64.** FPS (mean frame time). GP1 `3f0396ed…` against WOJ `4570fbc2…`.

| Section | GP1 | GP1 faces / triangles per frame | WOJ, FrameQueue 1 (shipped) | WOJ, FrameQueue driver | WOJ city triangles | GP1 ÷ WOJ frame time (shipped / driver) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| city-turn | 142.4 (7.02 ms) | 3,562 / 8,390 | 434.0 (2.30 ms) | 710.1 (1.41 ms) | 10,500–12,000 | 3.1 / 5.0 |
| city-ahead | 90.2 (11.09 ms) | 5,593 / 13,226 | 450.6 (2.22 ms) | 735.6 (1.36 ms) | 10,100–14,900 | 5.0 / 8.2 |
| sky | 452.8 (2.21 ms) | 978 / 1,941 | 497.3 (2.01 ms) | 828.5 (1.21 ms) | — | 1.1 / 1.8 |
| ground | 525.3 (1.90 ms) | 644 / 1,268 | 541.1 (1.85 ms) | 934.1 (1.07 ms) | — | 1.0 / 1.8 |
| forward | 685.7 (1.46 ms) | 504 / 992 | 459.9 (2.17 ms) | 629.9 (1.59 ms) | — | 0.6 / 0.9 |

A repeat pair agreed: GP1 136.2 and 90.2 FPS in the two city sections, and WOJ 435.9 and 454.7 FPS. GP1's 99th-percentile city frames were 11.4–13.0 ms, against WOJ's 3.2–3.3 ms.

**i686.** GP1 `a0a174be…` against WOJ `abc887c9…`. Both used the shared i386 libraries in `.local/toolchain/sysroot`. WOJ was flown with its shipped frame queue only.

| Section | GP1 | WOJ, FrameQueue 1 | GP1 ÷ WOJ |
| --- | ---: | ---: | ---: |
| city-turn | 97.5 (10.26 ms) | 342.3 (2.92 ms) | 3.5 |
| city-ahead | 62.4 (16.02 ms) | 380.2 (2.63 ms) | 6.1 |
| sky | 304.5 (3.28 ms) | 434.0 (2.30 ms) | 1.4 |
| ground | 383.4 (2.61 ms) | 496.4 (2.01 ms) | 1.3 |
| forward | 494.8 (2.02 ms) | 345.6 (2.89 ms) | 0.7 |

<a id="woj-flights-without-shadows"></a>

**Correction, 10 December 2026: the WOJ flights ran without vehicle shadows.** Every offscreen WOJ flight above turned shadows off on its first flight frame. Its log reads `[shadows] OpenGL shadow error 1282; disabled for this session`. WOJ's loading screen calls `glDrawBuffer(GL_FRONT)` on SDL's offscreen EGL surface, which has no front buffer. The shadow pass then read that leftover error as its own. A player's double-buffered window does not raise it. WOJ's shadow pass now clears stale errors first, as its other error checks already did ([WOJ record](../../gp2/docs/DEVELOPMENT.md#shadow-rewrites)). GP1 flew with its shadows on, so the WOJ columns above are not like for like.

The same WOJ route, settings and machine with shadows working gave these figures. They come from two flights each of the control players `04e4d63b…` (x86-64) and `0704d857…` (i686), flown 10 December 2026 between 14:54 and 15:05. Each player is the installed source plus that error fix and five frame-log columns, with FrameQueue 1 and shipped `GPoliceWOJ.ini`:

| Section | WOJ x86-64, shadows on | GP1 ÷ WOJ frame time | WOJ i686, shadows on | GP1 ÷ WOJ frame time |
| --- | ---: | ---: | ---: | ---: |
| city-turn | 269.2–270.7 | 1.9 | 172.9–174.9 | 1.8 |
| city-ahead | 308.4–309.8 | 3.4 | 176.4–176.6 | 2.8 |
| sky | 358.0–362.3 | 0.8 | 228.7–245.7 | 0.8 |
| ground | 376.7–383.9 | 0.7 | 182.5–182.9 | 0.5 |
| forward | 271.2–286.7 | 0.4 | 171.9–172.0 | 0.35 |

With shadows on, WOJ also draws for longer: 2.38–2.72 ms a city frame on x86-64 against 1.26–1.36 ms above. Its per-triangle and per-draw fit therefore excludes the shadow pass. The conclusions about GP1's own per-face cost and what to rewrite are unchanged, because they rest on GP1's profile. Only the size of the gap to WOJ changes. Shadows also make WOJ slower than GP1 outside the city on this route.

### Cost per face

Fitting each frame's time against what it drew, over every route section after the load, gives the shape of the gap:

| Game and build | Fixed cost per frame | Cost per face or triangle |
| --- | ---: | ---: |
| GP1 x86-64 (both flights) | 0.55–0.58 ms | **1.85 µs per face** (2.92 µs per draw) |
| GP1 i686 | 0.75 ms | **2.69 µs per face** (4.22 µs per draw) |
| WOJ x86-64, drawing time | 1.13–1.16 ms | **0.009–0.013 µs per city triangle**, 0.95–1.34 µs per city draw |
| WOJ i686, drawing time | 1.35 ms | 0.008 µs per city triangle, 0.93 µs per city draw |

GP1's fixed cost is lower than WOJ's, which is why it wins in the `forward` section. Its cost per face is about 150–200 times WOJ's cost per triangle. "Face" here is the frame log's `packets` count: one original polygon, a triangle or a quad.

### ThinkPad T43

Field runs returned on 6 December 2026: Pentium M at up to 1.73 GHz, ATI RV370 with Mesa 22.3.6 r300, 640 × 480 windowed, each game's T43 base profile.

| | GP1 USB v7.1 (`9279246b…`), run 01, untimed | WOJ USB v7 (`415427ff…`), run 01 (50 FPS cap) | WOJ run 07 (60 FPS cap) |
| --- | --- | --- | --- |
| city-turn | **25.74 FPS**, work 38.06 ms, 1,778 faces, 1,038 draws, 4,108 triangles | **48.97 FPS**, drawing 8.16 ms, 305 city draws, 4,226 city triangles | **60.0 FPS**, drawing 8.43 ms, 304 city draws |
| city-ahead | 35.17 FPS, work 27.53 ms, 1,408 faces, 638 draws | 50.03 FPS, drawing 7.13 ms | 59.95 FPS, drawing 6.29 ms |
| sky | 58.59 FPS (60 FPS cap), work 9.94 ms, 338 faces | 48.51 FPS | 60.01 FPS |

The GP1 figures exclude the 66–70 frames at the start of `city-turn` that drew no city ([correction](BENCH-DETERMINISM-20261209.md)). On the T43, GP1 draws fewer triangles than WOJ and still takes twice as long. From the untimed run, each extra face costs about **19.5 µs**, against a fixed cost of about 9–10 ms. The timed run 02 splits a city-turn frame (47.32 ms with about 9 ms of timing overhead) into roughly equal thirds: `bridge` 16.06 ms, `draw` 14.45 ms and `engine` 16.67 ms. In `sky`, `engine` alone is 7.10 ms.

## Why the two games differ

| | GP1 (recompiled original + native bridge) | WOJ (native C++) |
| --- | --- | --- |
| World geometry | Original model and city-cell data in guest memory, walked by recompiled code each frame (`4718AC` → `471ED4`/`473400` → `474794` → `476A0C`; queued models `475020` → `487988`) | Imported once into vertex buffers or client arrays ([render.cpp](../../gp2/native/mission/render.cpp) `Renderer::mesh`) |
| Vertex transform and projection | CPU, per vertex, in Q14 fixed point: `4875B8`, then the projection in `489158`, with every guest access a `volatile` read or write | GPU, from one `glLoadMatrixd` per object |
| Clipping, back faces, lighting | CPU, per face, in `489434` (lighting through `4C2414` and `482180`) | Clipping and back faces on the GPU. Per-vertex colours are relit on the CPU only for groups in view |
| Hand-off to the renderer | A screen-space packet per face in guest memory, read back by the bridge with checked reads (about 20 per face), decoded, given a material and stream-packed | Direct GL calls per material group |
| Draw calls in a city frame | 1,750–3,400 at 1080p (about one per 1–2 faces); about 1,000 on the T43 | 500–700 at 1080p; about 300 on the T43 |
| City visibility | The original's cell walk and per-face tests | `visible8`: 8-triangle groups inside 64-triangle parents, view-tested |
| Simulation | Variable step, one step per drawn frame, about 0.05 ms | Fixed 50 Hz with blending between fields |

GP1's cost therefore grows with the number of faces. WOJ's grows with the number of visible groups and objects. Outside the city both games draw a few hundred faces, and GP1's lower fixed cost makes it as fast or faster.

## Where a GP1 city frame goes

The stage 3 sampled profile (x86-64 `77970271…`, shadow route, soft shadows, 1080p, 2 ms CPU-time samples), reanalysed using only frames that drew the city (3,988 frames, 3,401 faces and 1,750 draws per frame). CPU time per frame:

| Part | ms | Share | What it is |
| --- | ---: | ---: | --- |
| **Bridge** | **2.70** | 39 % | Checked guest reads 1.05 (of which `pthread_mutex_lock`/`unlock` 0.33, because heap reads such as the vertex records at `[53E020]` leave the pinned fast path), materials and other bridge work 0.73, decoding 0.56, stream packing 0.35 |
| **Recompiled world geometry** | **1.41** | 21 % | Per-face processing `489158`/`489434` 0.52, city-cell and object traversal 0.44, linked faces 0.20, model set-up, transform `4875B8` and the Q14 dot product `4C2414` 0.25 |
| **Vehicle shadows** | **1.81** | 26 % | Receiver capture in the world pass 0.42; the world-complete seam 1.40, of which driver time 0.91 (stencil shadows 0.51) |
| World-pass driver time | 0.14 | 2 % | Stream flushes inside the world pass |
| Texture registration and upload | 0.03 | 0.4 % | New textures as the city streams in |
| Everything else | 0.78 | 11 % | Cockpit `450400` 0.17, engine end 0.13, HUD `44C7D8` 0.12, animation 0.11, presentation 0.06, simulation scheduler `4684A0` 0.05 |
| **Total** | **6.86** | | i686 (`15f29932…`, program-counter samples only): 7.86 ms with 2,682 faces |

Driver time over the whole frame is 1.30 ms: stencil shadows 0.51, stream flushes 0.40, draw state 0.08, bloom 0.06, geometry upload 0.05, SMAA 0.05 and haze 0.04. Only 0.02 ms is texture upload.

## Corrections to earlier figures

The stage 3 sampled flights (9 December 00:10–00:14) ran before the [benchmark routes were fixed](BENCH-DETERMINISM-20261209.md) later that morning. Their `city-turn` section contains the 3.6 s mission-load frame and about 1,100 frames that drew no city. The [stage 4 assessment](NATIVE-MODEL-PATH-ASSESSMENT-20261209.md) averaged over all of those frames. Two of its figures change when only city frames are used. The stage 4 report's passages are labelled with this date, not rewritten.

1. **The "0.73 ms of texture upload" was the load frame.** With all frames, driver time under `gp_engine_texture_register` → `gp_render_texture_rgba` is 0.721 ms a frame. With city frames only it is 0.021 ms. A traced flight (`GP_BLOOM_TRACE=1`, x86-64 `3f0396ed…`, T43 route) confirms this. In the city, the port uploads **63 new textures in 1,641 frames of `city-turn` and 83 in 724 frames of `city-ahead`**. Each upload is to a different handle, and no handle is uploaded twice. Two images in `city-turn` appear under two handles each. Most uploads (264 + 356 + 28) happen at boot, the intro and the load. A content-addressed texture cache would shorten loading, but it would not raise the city frame rate.
2. **A complete native model path saves more than stated, by about the same share.** City frames only: **2.05 ms (1.42–2.64) of a 6.86 ms x86-64 frame** and **1.99 ms (1.34–2.60) of a 7.86 ms i686 frame**. The stage 4 report gave 1.6 ms (1.1–2.1) of 6.3 ms and 1.3 ms (0.9–1.7) of 5.8 ms, using its own savings fractions. Its recommendation still holds.

The stage 2 sampled flight on the T43 route (`profile-t43-soft-64`) shows the same thing more strongly. With all frames, the cockpit `450400` costs 1.76 ms, of which 1.65 ms is texture upload through linked faces. With city frames only, the cockpit costs 0.17 ms and texture upload disappears from the driver callers.

## What would have to be rewritten

There are three levels. Each level includes the one before it, except that Rewrite 3 replaces most of Rewrite 2. Savings use the city-frame profile above and the per-face fits. "Derived" means arithmetic on measurements with a stated assumption. The T43 figures assume that the laptop's untimed time per face splits in the same proportions as its timed parts, which a T43 profile has not yet confirmed. Effort is an estimate in working days, not a measurement.

### Rewrite 1 · Exact fast paths in the bridge and legacy submission

*Started 9 December 2026, the same day: see [Frame-rate rewrites](FRAMERATE-REWRITES.md) for what was built and how it was checked.*

No recompiled routine is replaced. The bridge reads the same bytes, and the renderer draws the same faces in the same order with the same state. Only the number of draw calls can fall.

1. **Oracle and live comparison harness** ([stage 4 step 1](NATIVE-MODEL-PATH-ASSESSMENT-20261209.md#recommendation)), needed by everything after it.
2. **Per-model validated reads** (stage 4 step 2). Validate each model's vertex-record and face spans once, then read them directly without the per-read lock. This targets the 1.05 ms of checked reads.
3. **Material resolution cache.** Resolve a face's material once per texture handle, revision, flags and draw state, not once per face. Keep the per-face receiver and bloom decisions as they are. This targets part of the 1.08 ms of materials and packing.
4. **In-order draw merging on the OpenGL 1.4–2.1 renderer.** Merge consecutive faces with identical state into one draw without reordering them. This is the existing T43 roadmap item ["Reduce GP1 city draw preparation" (reference)](HISTORICAL-REFERENCES.md#ref-14313e6c9452). It applies to every legacy driver, and its gain must be measured.

   *Correction, later on 9 December 2026: this merging already exists. `draw_packet` in `native_render.c` queues gameplay packets in adjacent, unreordered runs when primitive, texture, material, fog and visibility match, and the OpenGL 1.4–2.1 renderer receives one `legacy_draw` call per run ([renderer guide](NATIVE-RENDERER.md)). Item 4 needs no new code; see [the rewrites guide](FRAMERATE-REWRITES.md#rewrite-1--in-order-draw-merging-was-already-present). The T43 saving range for Rewrite 1 must be measured again without this item.*

| | x86-64 | i686 | T43 (derived) |
| --- | --- | --- | --- |
| Saving | 0.6–1.4 ms of a 6.86 ms city frame (likely 1.1), about 0.31 µs a face | about 0.45 µs a face | 4–8 ms of 38 ms |
| City sections afterwards | city-turn about 5.9 ms (170 FPS), city-ahead about 9.4 ms (107 FPS) | city-turn about 8.6 ms (116 FPS), city-ahead about 13.5 ms (74 FPS) | city-turn about 30–34 ms (29–33 FPS) |
| Effort | 16–25 days | | |
| Optimisation rule | Exact by construction: the same reads, and the same faces drawn in the same order with the same state. Applies to every architecture and renderer | | |

### Rewrite 2 · An exact native world pipeline

*(Later on 9 December 2026: Rewrite 2 was started and then [closed](FRAMERATE-REWRITES.md#rewrite-2--closed) by the user. The native transform is in the game, exact; the native projection was exact but slower and is not; the rest of step 3 was not started; and step 4 continues as separate work. The items below are the assessment as written.)*

This completes [option C (reference)](HISTORICAL-REFERENCES.md#ref-23320c016df9) (item 1) and adds three things to it (items 2–4).

1. **Stage 4 steps 3–6.** Native transform and projection, then native per-face processing for textured faces with a direct hand-off, then linked faces, then acceptance.
2. **Fused emission.** The native face path writes its vertices straight into the renderer's stream in final form. It still writes every guest field that original code later reads, but the bridge no longer re-reads and decodes the face packet.
3. **Native receiver capture.** Vehicle-shadow receivers are recorded from the native face data in the same order, instead of from decoded packets.
4. **Native city-cell traversal** (`471ED4`, `473400`, `474794`, `476A0C` and related routines). It must keep the same order, the same queue and the same guest writes.

Every piece keeps the original integer arithmetic and the original order, so the oracle can require zero differences.

| | x86-64 | i686 | T43 (derived) |
| --- | --- | --- | --- |
| Saving | 2.2–3.7 ms of a 6.86 ms city frame (likely 3.0, about 43 %), about 0.87 µs a face | about 1.26 µs a face | 10–15 ms of 38 ms |
| City sections afterwards | city-turn about 3.9 ms (255 FPS), city-ahead about 6.2 ms (160 FPS) | city-turn about 5.7 ms (175 FPS), city-ahead about 8.9 ms (112 FPS) | city-turn about 23–28 ms (36–43 FPS) |
| WOJ afterwards | still 1.7–2.8 times faster at shipped settings, 2.8–4.6 times uncapped | 2–3.4 times | WOJ holds 50–60 FPS |
| Effort | 55–85 days in total, including Rewrite 1 | | |
| Optimisation rule | Exact if the oracle shows zero differences in pictures, guest writes, allocator state and emitted draws. General | | |

What it leaves: the driver's 1.3 ms (stencil shadows, per-command draws, bloom, SMAA), the remaining shadow work, the native code's own cost, and the cockpit, HUD and game logic. GP1 would still draw about one call per one to two faces, because consecutive faces mostly change texture. Reordering faces by texture could change which of two faces at the same depth is drawn last, and it would change the order of blended faces. Packing textures into atlases or arrays needs texture arrays (OpenGL 3.0), which the T43 lacks, or wrap arithmetic in shaders, which changes filtering at the atlas edges. Neither is exact on every system.

### Rewrite 3 · GPU-resident world geometry, as WOJ does it

This is [option D (reference)](HISTORICAL-REFERENCES.md#ref-f46056586bb9). Load each model and city cell into GPU buffers once and draw them with one matrix per object. Lighting, clipping, back-face rejection, animated texture selection, LOD switching, haze and depth fade, blended-face order, linked faces (decals), shadow receivers, bloom and smoke all move to world space. The recompiled game logic keeps running. Its world traversal becomes a list of visible objects.

| | x86-64 | T43 (derived) |
| --- | --- | --- |
| City frame | about 1.8–2.6 ms (380–550 FPS): WOJ's 1.4 ms city frame plus GP1's cockpit, HUD and game logic | about 16–20 ms (50–60 FPS): WOJ's 8–8.5 ms city drawing plus GP1's 7 ms fixed `engine` part |
| Against WOJ | In line with WOJ's shipped 434–451 FPS | In line with WOJ's 50–60 FPS |
| Effort | 50–80 days, plus acceptance against tolerances across every mission. Rewrite 1's oracle and the traversal knowledge carry over; Rewrite 2's per-face work largely does not | |
| Optimisation rule | **Not exact.** The original projects and clips in integer screen space; the GPU does both in floating point. Polygon edges move by fractions of a pixel, so edge pixels differ by much more than one 8-bit step, and clip-generated vertices differ near the screen edges and the near plane. Point 1 of the rule fails unless the user accepts an explained difference. Exact integer emulation in vertex shaders needs GLSL 1.30 integers, which the T43's R300 does not have (point 2 would fail). It also cannot reproduce clipping, which the original does after projection. *(11 December 2026: true of the world-space form described here. The [GPU-resident geometry plan](GPU-RESIDENT-GEOMETRY.md) keeps the original's integer screen positions in its Phase A, so Phase A is exact. Only its Phase B, positions on the GPU, needs a pixel comparison.)* | |

### Summary of the three rewrites

| | Rewrite 1 | Rewrite 2 | Rewrite 3 |
| --- | --- | --- | --- |
| x86-64 city-ahead (now 11.09 ms, 90 FPS) | about 9.4 ms, 107 FPS | about 6.2 ms, 160 FPS | about 2–2.6 ms, 380–500 FPS |
| T43 city-turn (now 38 ms, 26 FPS) | 30–34 ms | 23–28 ms | 16–20 ms |
| Same pictures | Yes | Yes | No: needs the user's decision |
| Effort (days) | 16–25 | 55–85 | 50–80 + acceptance |

## What does not need rewriting

* **The simulation and game logic.** The scheduler `4684A0` costs 0.05 ms of a city frame. A fixed time step like WOJ's would change gameplay and [attract-demo timing](ATTRACT-PLAYBACK-20261208.md) and would not speed up drawing.
* **Texture registration and upload.** These cost 0.02–0.03 ms of a city frame ([correction 1](#corrections-to-earlier-figures)). A content cache would only shorten loading.
* **The cockpit, HUD and presentation.** These cost about 0.35 ms together.
* **The lift itself.** Register locals and flat i686 memory are already installed (stages 1–2, [LIFTED-REGISTERS.md (reference)](HISTORICAL-REFERENCES.md#ref-e35345e28bf1)). A fixed guest base gained nothing on x86-64 ([structural options A2 (reference)](HISTORICAL-REFERENCES.md#ref-a65e2ddb1a7f)).
* **The GPU side on the workstation.** With the city in view, presentation takes 0.06 ms of CPU. The frame is limited by the CPU submitting faces, not by the graphics card.

## Recommended order and decision points

1. **Rewrite 1 now.** It is exact, it applies everywhere, it is cheap, and its first two parts are stage 4 steps 1–2. Gates: the oracle agrees with itself on replay. Pictures and guest writes are identical, and the same faces are drawn in the same order. The measured `bridge` saving is at least 0.3 ms on x86-64.
2. **Measure Rewrite 1 on the T43,** with an untimed run and a `GP_FRAME_PARTS` run of `sh play.sh bench-gp1`. The T43 is where the gap matters to players: about 26 FPS in the city against WOJ's 50–60. On the workstation, GP1's slowest city section already averages 90 FPS (12.5 ms at the 99th percentile).
3. **Decision for the user:**
   * **Rewrite 2:** exact, about twice as fast in the city, three to four months of work. WOJ remains faster.
   * **Rewrite 3:** in line with WOJ, a similar amount of work, but pictures differ at polygon edges, which the rule does not allow without the user's explicit acceptance.

   Doing both would duplicate most of the per-face work. Rewrite 1 is useful either way.

## A separate lead in Weapons of Justice

Every WOJ flight here had frames in which the city path reported all **413,020** static triangles: 237–514 of about 25,000–40,000 frames on x86-64 and 2,050 of 20,945 on i686. Those frames took 4.8–7.1 ms of drawing, against 1.2–1.4 ms for the others. They begin at fields 102–104 and recur along the route. This is an observed, untested lead. It may be an intended full-city draw, for example while the view test has no camera, or it may be a culling gap. If it is a gap, it could cost hitches on the T43. It does not change the comparison above. [WOJ record (reference)](HISTORICAL-REFERENCES.md#ref-eee8ea0b4521)

## Reproduction and limits

**Disc and data.** GP1: English PC OEM v1.19.2 prepared image `26102bf8…`, OEM `GPOLICE.EXE` `7bfd6236…`. WOJ: PAL SCES-01625.

**Builds.** GP1 x86-64 `3f0396eda06330ec14900419aeeea792efcd67195b317a37aa636702ebc9aeec`, i686 `a0a174be2f43005bd62a2ac48abdf17fe790c4e28bfb672c16c98eceefcb3aab` (commit `13f5eea`). WOJ x86-64 `4570fbc2c92c8de2262f99c504b9ed1c10b35442bd5e891899db9a9a403c22cd`, i686 `abc887c934b22976d5a34b92afa956069aae095c8dc786d84fcea42aa7b6e63c`. Route `bench/t43-mission1.txt` `ac122d48…`. Pad `gp2/verification/t43/bench-patrol.pad` `e3eb1cb2…`. WOJ configuration `gp2/config/GPoliceWOJ.ini` `ea0e0883…`.

**Commands.** GP1, from `gp1`:

```bash
python3 -B scripts/bench_shadows.py run .local/framerate-gap-20261209/gp1-64-hard-t43 --binary build/gpolice-native --bits 64 --mode hard --route bench/t43-mission1.txt --cpus 3-5,9-11 --label gp1-64-hard-t43
```

Use `--binary build32/gpolice-native --bits 32` for i686. WOJ uses the private wrapper `gp2/.local/framerate-gap-20261209/run-gp2.sh OUTDIR 64|32 1|driver 3-5,9-11`. It creates a fresh private HOME and XDG tree, copies the shipped INI and passes it with `--config`, sets a private `WOJ_SAVE_DIR`, uses the SDL offscreen and dummy-audio drivers, and runs `./play --native` (or `--32` with the shared i386 libraries) `--first-mission --resolution 1920x1080 --windowed --vsync off --frame-rate uncapped --frame-queue Q --frame-log … --virtual-controller verification/t43/bench-patrol.pad`. It never reads `~/.config/gpolice-woj`. `gp2/.local/framerate-gap-20261209/compare.py` prints the paired tables.

The texture trace ran `traced_run.py OUT build/gpolice-native 64 hard bench/t43-mission1.txt GP_BLOOM_TRACE=1` from `gp1/.local/framerate-gap-20261209`. The city-frame profile analysis uses `CITY_ONLY=1` with `children.py`, `driver_callers.py`, `leaves.py` and `classify_city.py` in the same directory, over `gp1/.local/shadow-batch-20261208/profile/`. `estimate-city.json` holds the savings arithmetic. All of this is private.

**Limits.**

* Flight-to-flight variation is about 4 % in `city-turn`.
* WOJ's i686 flight was made with the shipped frame queue only.
* The settings differ slightly. WOJ also ran bloom and Remastered blur, which makes its figures conservative.
* The x86-64 profile has full call stacks. The i686 profile has program counters only.
* The T43 figures come from the 6 December field runs with USB v7 and v7.1 players. The T43 split of each rewrite's saving is derived, and a T43 sampled profile has never been taken.
* Effort figures are estimates.
* No prototype of any rewrite was built for this assessment.
