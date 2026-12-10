# Native model drawing path: assessment · 9 December 2026

This is [roadmap stage 4 (reference)](HISTORICAL-REFERENCES.md#ref-9d1e1979e951) and the Beta 3 item in the [joint roadmap (reference)](HISTORICAL-REFERENCES.md#ref-a4f64f9b420a). It asks whether G-Police should replace the recompiled ("lifted") code that draws 3D models with hand-written native C, how much frame time that would save on each architecture, what the replacement would have to reproduce exactly, and how a prototype would be checked. It is an assessment only. Nothing in the game changed, no source file under `src/` or `tests/` was edited, and a production rewrite remains a separate decision for the user.

**Recommendation in one paragraph.** Proceed partially. On the workstation's busiest Mission 1 city views a complete native model path would save about **1.6 ms of a 6.3 ms frame on x86-64** (range 1.1–2.1 ms) and about **1.3 ms of a 5.8 ms frame on i686** (range 0.9–1.7 ms, from fewer draws in those flights; 2.2 ms at the x86-64 flights' draw count). Almost half of that saving comes from the bridge's checked guest reads and face decoding, not from the recompiled arithmetic. The complete path is roughly 33–49 working days with a real risk of guest-visible differences. The first three steps below, an oracle, per-model validated reads and a native transform and projection, cost 12–18 days and should deliver 0.6–1.1 ms on x86-64. Decide on the per-face and linked-face rewrites only after those steps are measured and after a T43 run gives the missing laptop profile. [Recommendation and stopping criteria](#recommendation)

*Corrected 9 December 2026.* The sampled flights used here put the 3.6 s mission-load frame and about 1,100 frames without the city into `city-turn`. With city frames only, a complete native path saves **2.05 ms (1.42–2.64) of a 6.86 ms x86-64 frame** and **1.99 ms (1.34–2.60) of a 7.86 ms i686 frame**, using this report's fractions. The recommendation stands. The [frame-rate gap assessment](FRAMERATE-GAP-ASSESSMENT-20261209.md#corrections-to-earlier-figures) also shows that GP1 would remain well behind Weapons of Justice after this path, and why.

Related documents: the first estimate in [structural options, section C (reference)](HISTORICAL-REFERENCES.md#ref-23320c016df9), which this report refines; the [stage 3 shadow report](SHADOW-BATCHING-20261208.md), whose profiles it uses; the [stage 2 register release (reference)](HISTORICAL-REFERENCES.md#ref-6058369fd124); and the [code-size and incremental replacement brief (reference)](HISTORICAL-REFERENCES.md#ref-b12c57a6e020), which Claude keeps and which this report does not repeat.

## Contents

- [Terms used here](#terms-used-here)
- [Evidence used](#evidence-used)
- [Where the model path's time goes](#where-the-model-paths-time-goes)
- [Estimated savings](#estimated-savings)
- [The original path, traced](#the-original-path-traced)
- [What each per-face native feature needs](#what-each-per-face-native-feature-needs)
- [Comparison design for a prototype](#comparison-design-for-a-prototype)
- [Recommendation](#recommendation)
- [Calibration microbenchmark](#calibration-microbenchmark)
- [Reproduction and limits](#reproduction-and-limits)

## Terms used here

* **Lifted code.** The original `gpolice.exe` x86 routines translated to C by the pinned recompiler (`scripts/lift.sh`, output in the ignored `generated/` directory). A routine at original address `489434` becomes `sub_00489434`. Every guest memory access goes through a `volatile` read or write, and every instruction updates flag snapshots, so the compiler cannot optimise across them as it would ordinary C.
* **Guest memory.** The original program's 32-bit address space as the port maps it. "Guest-visible" means a value some original code could later read.
* **Native bridge.** The port's hand-written C that the lifted renderer calls instead of the original Direct3D code. For textured faces it is `gp_native_textured_variant_entry` in [engine_bridge.c](../src/render/engine_bridge.c), which decodes the face with [engine_textured_variants.c](../src/render/engine_textured_variants.c) and draws it through [engine_live_material.c](../src/render/engine_live_material.c).
* **Checked read.** `hle_vm_read` in the pinned runtime (`third_party/pcrecomp/runtime/win32hle/guest_mem.c`): a guest read that fails safely on an unmapped address instead of crashing. It takes the runtime's reservation lock outside pinned reservations.
* **Q14, Q8.** Fixed-point formats: a Q14 value is an integer equal to the real value × 16,384; Q8 is × 256.
* **Packet** and **draw.** The frame log's `packets` counts primitives handed to the renderer, mostly one per original face; `draws` counts the renderer's own batched draw calls.

## Evidence used

Every number below comes from one of these sources. "Measured" means sampled or timed in a recorded run; "derived" means arithmetic on measured figures with a stated assumption; "hypothesis" means not yet tested.

| Source | Build (SHA-256 prefix) | What it gives |
| --- | --- | --- |
| Stage 3 stack-sampler flights, soft shadows, route [shadow-mission1.txt](../bench/shadow-mission1.txt), 1920 × 1080, `ViewDepth = further`, `FullDetail = true`, `GroundDetail = sharp`, `AnimatedTextures = extreme`, GTX 1660 SUPER, NVIDIA 580.196.07, 9 December 00:10–00:14 AEST | stage 2 `367d90c4` (x86-64) and `9920402d` (i686) from `cf9082d`; stage 3 `77970271` and `15f29932` (commit `a56159b`) | Full call stacks on x86-64; program-counter-only samples on i686. Private data in `gp1/.local/shadow-batch-20261208/profile/` |
| One stage 2 x86-64 sampler flight on [t43-mission1.txt](../bench/t43-mission1.txt), same settings | `367d90c4` | A second route for x86-64. `gp1/.local/shadow-batch-20261208/profile-t43-soft-64/` (a workstation run, **not** the laptop) |
| [Stage 2 profile table (reference)](HISTORICAL-REFERENCES.md#ref-6058369fd124), 4 December | stage 2 release candidate (installed as `8a89c1d6…` x86-64, `196ae5a7…` i686) | Whole-frame lifted self time on heavier 1080p Further and Unlocked flights |
| [Structural options profile (reference)](HISTORICAL-REFERENCES.md#ref-2374edb191bc), 4 December | pre-stage-2 `48cecc70…` | The first estimate of section C |
| T43 field runs: [USB v5 profiled run (reference)](HISTORICAL-REFERENCES.md#ref-769d97e5d814) and [USB v7 parts (reference)](HISTORICAL-REFERENCES.md#ref-e386476ca926) | `fccb8063…`, `c8f77e5c…` | Per-call bridge costs and frame parts on the Pentium M with r300, OpenGL 2.1 legacy renderer |
| Lifted source of the routines, read in the ignored `generated/` tree and copied into `gp1/.local/native-model-assessment-20261209/lifted/` | lift used by the stage 3 build | The trace below |
| A private microbenchmark, [described below](#calibration-microbenchmark) | — | The lifted-to-native speed-up assumption |

Stage 3 was committed as `a56159b` before this assessment ran, so its figures are recorded results, not provisional ones. The tree was otherwise clean apart from the untracked `reference-images/`. No game process, build of the game or benchmark flight was run for this report; the profiles were reanalysed from disk.

The stack samples were taken every 2 ms of process CPU time on the main thread. A per-frame figure is samples × 2 ms ÷ frames in the chosen sections. For the city views, the sections are `city-turn` and `city-ahead` of the shadow route (5,096 frames for stage 3 on x86-64). The private analysis scripts `classify.py` and `estimate.py` assign each sample to one category by walking its call stack: a sample whose innermost frame is lifted code goes to that routine's category, and a sample in native code goes to the first recognised native function between it and the nearest lifted caller.

## Where the model path's time goes

The world pass, `4718AC`, contains all original 3D drawing: the recursive region walk (`471ED4`, `473400`), city cells (`474794` → `476A0C`), queued objects (`475020`/`4726D0` → `48FAC0`/`48FAE8`/`48FF4C` → `487988`) and the dome (`4AA474`). City cells do not call the model routine `487988`; `476A0C` sets up the cell and calls the same face loop `489158` and linked-face routine `48866C` directly. A native face path therefore serves cells and models alike, while the cell traversal itself would stay lifted.

**Measured, x86-64, stage 3, city views** (`77970271`, 5,096 frames, 1,375 draws and 2,682 packets a frame). Main-thread CPU was 6.29 ms a frame; the world pass was 4.38 ms of it.

| Part of the world pass | ms per frame | Native path can save it? |
| --- | ---: | --- |
| Transform `4875B8` | 0.057 | Yes |
| Face loop and per-face clip, light and project `489158`, `489434` | 0.337 | Yes |
| Their lifted helpers (reference release `47F888`, `4707BC`, `471174`) | 0.066 | Yes |
| Q14 dot product `4C2414` | 0.048 | Yes |
| Model set-up `487988`, `48AC84` and helpers (`4871A8`, `48AF0C`, `48ADA8`) | 0.093 | Yes |
| Textured callback, lifted part `499138` | 0.010 | Yes |
| Linked faces `48866C`, `48D660`, `498430` and helpers (`48C264`, `48B9EC`, `4C2EA4`) | 0.153 | Yes |
| **Lifted model path, subtotal** | **0.764** | |
| Checked guest reads in the bridge and hooks (including the lock) | 0.824 | Mostly |
| Face decoding, excluding reads | 0.438 | Mostly |
| **Decode and checked reads, subtotal** | **1.262** | |
| Material bookkeeping, texture lookup and other bridge work | 0.572 | Partly |
| Draw packing and stream submission on the CPU | 0.277 | Little |
| **Material and packing, subtotal** | **0.849** | |
| Vehicle-shadow receiver capture (`gp_native_shadow_surfaces_add_pair`) | 0.326 | No |
| Texture registration and upload (`gp_engine_texture_register` → driver) | 0.728 | No |
| Driver time from stream flushes in the world pass | 0.107 | No |
| City-cell and object traversal, lifted, with helpers | 0.341 | No (stays lifted) |
| **Not saved, subtotal** | **1.502** | |

Outside the world pass, the remaining 1.91 ms (shadows at world completion, haze, bloom, SMAA, presentation and the rest of the game) is untouched by a native model path.

Two findings change the earlier picture:

1. **The lifted model code is now a small part.** In the 4 December profile `489434` alone took 0.71 ms; after the stage 2 register-local release and on this route, the whole lifted model path is 0.76 ms. Most of the saving now lies in the bridge: checked reads and decoding together cost more than all the lifted model code.
2. **0.73 ms is texture upload, not model drawing.** On this route `gp_engine_texture_register` re-registers textures inside the world pass and the driver uploads them. The route's settings include `AnimatedTextures = extreme`. The `t43-mission1.txt` flight with the same settings spent only 0.018 ms there, so the cost depends on what is in view. A native model path would not change it. Whether those uploads can be made cheaper is an **untested lead** for a separate change. *(Corrected 9 December 2026: the 0.73 ms was the mission-load frame inside `city-turn`. In frames that draw the city, texture upload is 0.02 ms. A traced flight found no texture uploaded twice in the city. The T43 route's stage 2 flight had the same upload in the cockpit `450400` instead (1.65 ms, also the load frame). See the [frame-rate gap assessment](FRAMERATE-GAP-ASSESSMENT-20261209.md#corrections-to-earlier-figures).)*

**Same sections, other profiles (measured, ms per frame).**

| Category | x86-64 stage 2 city (`367d90c4`) | x86-64 stage 3 city (`77970271`) | x86-64 stage 2, T43 route, city | x86-64 stage 3, dive and ground |
| --- | ---: | ---: | ---: | ---: |
| Main-thread CPU | 6.39 | 6.29 | 7.03 | 1.98 |
| World pass | 4.10 | 4.38 | 3.22 | 0.94 |
| Lifted model path | 0.718 | 0.764 | 0.654 | 0.225 |
| Decode and checked reads | 1.080 | 1.262 | 1.060 | 0.302 |
| Material and packing | 0.811 | 0.849 | 0.758 | 0.181 |
| Not saved (receivers, texture upload, driver, traversal) | 1.488 | 1.502 | 0.745 | 0.230 |
| Draws / packets a frame | 1,210 / 2,411 | 1,375 / 2,682 | 1,122 / 2,215 | 193 / 637 |

Stage 2 and stage 3 differ only in the shadow renderer, and the model-path categories differ between them by the traffic each flight met (stage 3 drew 14 % more). The [stage 3 report](SHADOW-BATCHING-20261208.md#frame-rates--8-december-2026) explains why single flights differ.

**i686.** The i686 sampler records only the interrupted program counter, so a sample cannot be assigned to the world pass by its callers. Lifted routines and bridge-only functions can still be timed by their own (self) samples. The i686 world-pass categories below are therefore **derived**: each x86-64 category is multiplied by the i686 ÷ x86-64 ratio of that category's self time in the same stage's flights. For example, stage 3 checked-read self time was 0.445 ms on i686 and 0.526 ms on x86-64, a ratio of 0.85, so the 0.824 ms x86-64 world-pass figure becomes 0.70 ms. Categories without a clean self-time match use the ratio of all lifted or all native self time.

| Category (derived, ms per frame) | i686 stage 2 city (`9920402d`) | i686 stage 3 city (`15f29932`) |
| --- | ---: | ---: |
| Main-thread CPU (measured) | 5.82 | 5.82 |
| Lifted model path | 0.512 | 0.528 |
| Decode and checked reads | 0.923 | 1.026 |
| Material and packing | 0.800 | 0.818 |
| Not saved | 1.327 | 1.329 |
| Draws / packets a frame (measured) | 720 / 1,650 | 782 / 1,736 |

The i686 flights drew 40–45 % fewer draws a frame than the x86-64 flights in the same sections, which is why their frames were cheaper. Per 1,000 draws, i686 is the more expensive architecture (below).

## Estimated savings

**Arithmetic.** For each category, saving = its measured (or derived) share × the fraction a native path is assumed to remove. The fractions are assumptions, chosen as follows:

| Category | Fraction removed, low / likely / high | Why |
| --- | --- | --- |
| Lifted model code | 50 % / 60 % / 75 % | The [microbenchmark](#calibration-microbenchmark) measured native C at 2.0–2.6 × the speed of the lifted transform, which removes 50–62 % of its time. Branchier per-face code with many small calls may gain more. |
| `4C2414` dot product | 75 % / 85 % / 90 % | Measured 6.8–10.6 × for the small helper, because the native version is inlined |
| Checked reads | 60 % / 80 % / 95 % | One validation per model draw or face list instead of about 15 locked reads per face; some per-face reads of live globals remain |
| Decoding | 50 % / 75 % / 90 % | Vertices go straight from native projection to renderer vertices without re-reading and re-checking the 32-byte guest records |
| Material bookkeeping | 0 % / 20 % / 40 % | Material events must still run per face to keep state; only repeated lookups can go |
| Draw packing | 0 % / 10 % / 30 % | Packets are still built one face at a time in the same order; at most a copy is avoided |
| Receivers, texture upload, driver, traversal | 0 % | Outside the replacement |

**Result (ms per frame).**

| Profile | Frame CPU | Low | Likely | High | Likely saving per 1,000 draws |
| --- | ---: | ---: | ---: | ---: | ---: |
| x86-64 stage 3, city views | 6.29 | 1.11 | 1.60 | 2.07 | 1.16 |
| x86-64 stage 2, city views | 6.39 | 0.98 | 1.43 | 1.85 | 1.18 |
| x86-64 stage 2, T43 route, city views | 7.03 | 0.94 | 1.36 | 1.76 | 1.21 |
| x86-64 stage 3, dive and ground | 1.98 | 0.29 | 0.41 | 0.52 | 2.11 |
| i686 stage 3, city views (derived) | 5.82 | 0.86 | 1.27 | 1.66 | 1.62 |
| i686 stage 2, city views (derived) | 5.82 | 0.79 | 1.18 | 1.55 | 1.63 |

For x86-64 stage 3 city views, the likely figure breaks down as lifted code 0.764 × ≈0.61 = 0.47, decode and reads 0.71–1.18 (likely 0.99), material and packing 0–0.31 (likely 0.14), giving 1.60 ms, about 25 % of the city frame's CPU. At the x86-64 flights' 1,375 draws, i686 would save about 1.5 / 2.2 / 2.9 ms (low / likely / high), because each draw costs more there.

**Comparison with the first estimate.** Section C of the [structural options (reference)](HISTORICAL-REFERENCES.md#ref-23320c016df9) estimated 2–3.5 ms of a 12.2 ms frame on the pre-stage-2 build and a heavier 1080p Further flight (3,122 draws). Applying the fractions above to that profile's own figures (lifted model self 1.46 ms, decode 1.47 ms of which reads 0.6, material and texture 0.6, draw and submission 0.9) gives 1.5 / 2.2 / 3.0 ms. The earlier upper bound was optimistic, and stage 2 has since removed part of the lifted cost. On heavier views than the shadow route the saving grows with the number of faces: the stage 2 release's lifted self time was 3.10 ms (i686, Further) and 3.75 ms (i686, Unlocked) a frame, and if the model path is the same 55–60 % of lifted self time as on the shadow route, its lifted part alone would save 0.9–1.7 ms there (**derived, not profiled by world pass**).

**ThinkPad T43 (missing data; derived bounds only).** The laptop cannot be run here, and no T43 profile splits lifted code by routine. Two field figures exist. The USB v5 `GP_ENGINE_PERF=1` run reported 5.26 µs decoding, 2.71 µs texture and 2.67 µs material per textured call, and the city turn ran at 29.37 FPS (34.0 ms) unprofiled. Profiling added about 5.9 ms a frame, roughly 1.5 µs per clock read on the T43's HPET clock, so each per-call figure is inflated by about 1.5 µs: about 3.8, 1.2 and 1.2 µs net. The records disagree on the number of calls in a frame: the profiler reported about 221 calls "a pass", while the benchmark counts about 800 renderer draws a city-turn frame. The lifted model path is estimated from the workstation's i686 cost per packet (0.30 µs) scaled by the T43-to-workstation decode ratio (3.8 ÷ 0.59 µs, about 6.4 ×), giving about 1.95 µs a call. With the same fractions:

| T43 city turn (derived) | Low | Likely | High |
| --- | ---: | ---: | ---: |
| If 221 calls a frame | 0.7 ms | 1.0 ms | 1.3 ms |
| If 800 calls a frame | 2.5 ms | 3.7 ms | 4.7 ms |

That is 2–14 % of the 34 ms frame. The [USB v7 parts (reference)](HISTORICAL-REFERENCES.md#ref-e386476ca926) put `bridge` at 4.73 ms and `engine` at 8.35 ms averaged over the whole flight, with timing overhead included, which is consistent with either reading. A T43 run that logs bridge calls per frame, untimed (`sh play.sh bench-gp1` run 01 against run 02, or a frame log with a packet count), would settle it. The GL 1.4 and 2.1 legacy renderers consume the same vertices as GL 3.2+, so the CPU saving applies to every renderer; driver and GPU time do not change.

## The original path, traced

**Source facts** from the lifted code (`generated/recomp_0074.c`, `0085`–`0087`, `0089`, `0095`, `0096`, `0134` for the stage 3 build) and the native hooks that `scripts/integrate_native_render.py`, `integrate_native_haze.py`, `integrate_world_options.py` and `integrate_native_shadows.py` splice into it.

### Order of work for one model

1. **Bracket (stays lifted).** The queue-drain call sites `48FBBE`, `48FBDC` and `4901C0` call `487988` between `gp_native_shadow_live_draw_begin` and `_end` in [native_shadow_live.c](../src/render/shadows/native_shadow_live.c), inserted by [integrate_native_shadows.py](../scripts/integrate_native_shadows.py). The bracket opens the bloom "plain" scope for the model's archive record and decides vehicle-shadow caster suppression. Replacing `487988` from its entry keeps this bracket unchanged.
2. **Set-up, `487988` (532 instructions).** Reads the object transform: Q14 basis at +0x00, position at +0x16 and Q8 scale at +0x4A. Writes about 30 fields of the renderer context block `53DF34`–`53E07E` and allocator words `800508`–`80051E`. Seven signed divisions (`idiv`) at `487BFD`–`487DE2` compute projected centre terms as `(position × 256 + half) ÷ scale`, stored at `53DFD8`, `53DFC8`, `53E010` and `53DFC0`. With extended draw distance active, `gp_world_ratio` in [world_options.c](../src/world_options.c) replaces one of them with a 64-bit division that saturates instead of overflowing. Calls `4871A8` (context set-up from the shape record, which uses the per-frame allocator `4C1F84` three times), `4875B8`, the face loops and level-of-detail helpers.
3. **Transform, `4875B8` (321 instructions, 18 multiplies, no division).** The vertex format is the low two bits of the shape's word at +2. Format 1 stores three int16 coordinates per vertex. Format 2 stores indices into three per-axis tables; the routine first multiplies each table entry by one column of the Q14 basis into 32-bit products, then forms each vertex by adding or, when the index's bit 15 is set, subtracting those products. In both, each camera-space coordinate is a 32-bit sum of int16 × Q14 products, shifted right 14 bits arithmetically (rounding towards minus infinity) and truncated to int16. Results go into 32-byte vertex records at the address held in `53E020`: camera X, Y and Z at +0x18, +0x1A and +0x1C, and +0x1E = `0x80`, a "not yet projected" flag. Sums cannot overflow 32 bits for int16 × Q14 inputs.
4. **Face loop, `489158` (208 instructions).** Walks the face groups in `53DFE4` in stored order. A group entry of `0xFFFF` is a child object: the loop aligns the allocator cursor `800644` to 4 bytes, saves the context block with `48DDA8`, increments the nesting counter `541D64`, calls the child's draw routine through `[edi+0x20]`, then restores the counter, the context (`48DF88`) and the cursor. For each face it records the face pointer in `53E000` and its corner count in `53E04A`, and projects each corner whose +0x1E flag is set, once per model draw:
   * `z = (Z(+0x1C) + [53E010]) >> shift` with shift from `53E064`;
   * `sx = ((X × fx) >> shift + [53DFD8]) ÷ z`, then `>> 1`, stored as int16 at +0x00; `fx` is the high word of `53E05A`;
   * `sy` likewise with Y, `53E05C`, shift `53E060` and `53DFC8`, at +0x02;
   * depth at +0x10 = `[53E030]+8` + `(Z × scale) >> 8`.
   Each division is a truncating signed `idiv` followed by an arithmetic shift, so the result rounds towards zero first and then towards minus infinity. The order matters and must be kept. The flag byte is then cleared.
5. **Distance fade, in `489158`.** For faces whose flags allow fade, the average corner depth × `[53E068]` `>> 8` + `[53DFE0]` is compared with the far limit `53DFF8` and fade start `53DFFC`. Beyond the start, the fade is `((far − depth) << 14) ÷ [53DFEC]`, a Q14 value at `53E070`; nearer faces get `0x4000`. Native hooks change this: `gp_native_haze_keep_polygon` ([native_haze.c](../src/render/native_haze.c)) keeps faces that span the far limit when atmospheric haze is pending, `gp_native_distance_active()` forces full visibility for the radial fade, and `gp_world_fade` uses a 64-bit division or the atmospheric Q14 curve when extended distance is active.
6. **Per-face processing, `489434` (1,779 instructions).** Branches on the face flags at `53E048`/`53E049` (triangle or quad, flat, shaded or textured, translucent). Lighting loops over the light table (count at `525718`), takes the Q14 dot product of the face normal with each light through `4C2414`, clamps it to ±`0x4000` and maps it with `482180` to a shading index. Textured faces select an animated frame through `4D4988`, which uses two unsigned divisions (`div`), or the global frame at `800674`; take a reference on the texture record (`47F8B8`, or an increment of the word at record − 6); call the drawing callback through the function table at `525674`–`5256B0` (the second half when flag `0x100` is set); release the reference (`47F888`); and restore `52A327`. Writes `53DF88`, `53DFB8`, `53DFBC`, `53DFC4`, `53E004`–`53E00C`, `53E01C`, `53E072`, `53E080` and `52A327`.
7. **Callback.** For textured faces the table holds `499138` (and `499608`, `49B5E4`, `49B5F4`). The integrated hook returns from `499138` as soon as `gp_native_textured_variant_entry` succeeds, so the original x87 body, which would fill a Direct3D vertex buffer and write `57963C`–`57968C`, does not run in the port today. The native bridge then reads the face again: the scene block at `53E000`, the corner list, each 32-byte vertex record, the texture record at `5429E0` + 72 × index, its slot at `5694D0`, opacity and fog at `579604`, blend words at `5429B8` and the material owner. That is the "53E000 round trip" a native path would remove. Untextured faces use `496530` and `gp_native_polygon_variant_entry`.
8. **Linked faces, `48866C` (836 instructions) → `48D660` → `498430`.** A second face path for edge-linked textured faces, used by city cells and some models. It has its own projection (`idiv` at `488A57`, `488A8F`), the same fade division at `4889AA`, six allocator calls, helper `48C264` (950 instructions, two `4C2414` dot products) and its own per-face callback, which reaches `gp_native_engine_textured_face`. The [linked textured decoder](NATIVE-TEXTURED-VARIANTS.md#combat-edge-stream-correction--2026-11-03) already reproduces the original edge-walk rules.
9. **City cells, `476A0C` (286 instructions).** Calls `47725C` for projection set-up (two `idiv`, wrapped by `gp_world_projection` for extended distance), `4871A8`, `489158` and `48866C`, and switches ground meshes at `476B5A` (`gp_world_ground_near`). A native face path would be entered from here as well as from `487988`.

### Integer formats and rounding

| Value | Format | Rounding and range |
| --- | --- | --- |
| Model vertex coordinates | int16 | — |
| Object basis | 9 × int16, Q14 | Products kept in 32 bits |
| Camera-space vertex | int16, after `>> 14` | Arithmetic shift: towards minus infinity; truncated to 16 bits on store |
| Object scale | uint16, Q8 | Depth `(Z × scale) >> 8`, arithmetic |
| Projected X, Y | int16 | Truncating `idiv`, then `>> 1` arithmetic |
| Fade | Q14 int16 at `53E070` | Truncating `idiv`; `0x4000` when not faded |
| Light term | Q14, clamped to ±`0x4000` | `4C2414` sums three products and shifts `>> 14` |

`4C2414` is not a division helper, as the earlier table described it. It is a 27-instruction Q14 dot product of two int16 vectors, `(a.x·b.x + a.y·b.y + a.z·b.z) >> 14`, stored as int16. The divisions in the path are the `idiv` instructions in `487988` (7), `489158` (3), `48866C` (4), `47725C` (2), `4880A0`/`4882AC` and `48EF80` (other draw variants), the two unsigned `div` in `4D4988`, and x87 `fdiv` in the original callback bodies, which the port bypasses.

**A lift convention a native path must copy.** The recompiler turns a division by zero, or `INT_MIN ÷ −1`, into quotient 0 and remainder 0 instead of the processor fault the original would raise. The port's behaviour today is that convention, so a native implementation must reproduce it, including in the projection, where `z >> shift` can be zero for a vertex at the camera plane. `gp_world_divide` has its own convention (zero, or saturation for ratios) and counts these cases in its diagnostics.

### Guest memory and allocator effects

| Routine | Writes (absolute addresses) | Notes |
| --- | --- | --- |
| `487988` | 29 fields in `53DF34`–`53E07E`; `800508`, `80051A`, `80051E` | Context for the following faces |
| `4871A8` | 17 fields in `53DE84`–`53E054` | Shape record, vertex and face pointers |
| `4875B8` | none absolute; the vertex records at `[53E020]` | 32 bytes a vertex |
| `489158` | `53DF00`, `53DF20`, `53DFB8`, `53DFDC`, `53E000`, `53E048`, `53E04A`, `53E070`, `541D64`, `800644` | Face pointer, flags, fade, nesting, cursor |
| `489434` | `52A327`, `53DF88`, `53DFB8`, `53DFBC`, `53DFC4`, `53E004`–`53E00C`, `53E01C`, `53E048`, `53E072`, `53E080`; texture reference counts | Face state seen by the callback |
| `48866C` | 16 addresses, including `51DEC8`, `53DEFC`, `800510`–`800524`, `800644` | Linked-face state |
| `4C1F84`, `4C2020` | `800630`, `80063C`, `800644` | Per-frame allocator and its reset |
| `48DDA8` / `48DF88` | 44 context fields | Save and restore around child objects |
| Native `gp_native_material_commit` | `57963C`–`579648` | Material cache mirror, already native |

Counts come from the stores in the lifted bodies (`MEM*(constant) = …`); stores through registers, mostly into the vertex records and the allocator's blocks, are additional. The renderer context block is read by later original code (for example the restore at `48DFA9` noted in [engine_bridge.c](../src/render/engine_bridge.c)), so a native path must write every field the lifted code writes, with the same values, before returning, unless a reader audit proves a field dead. The allocator cursor must end each call where the lifted code leaves it, because later allocations in the frame depend on it.

## What each per-face native feature needs

| Feature | Where it runs today | Input it needs from each face |
| --- | --- | --- |
| Vehicle-shadow receivers | `draw()` in [engine_live_material.c](../src/render/engine_live_material.c) calls the world observer that [native_shadow_live.c](../src/render/shadows/native_shadow_live.c) installs; it reaches `gp_native_shadow_surfaces_add_pair` | Final renderer vertices and indices of opaque, depth-writing world faces, in draw order, with the depth layer; the `gp_native_engine_depth_scale` factor from the transform at `53E018` + 0x4A |
| Haze keep | Hook at `4893EC` and in `48866C`, `4880A0`, `4882AC` | Corner list, corner count, vertex-record base and camera Z of each corner, `53DFF8`, `53DFE0`, `53E068` |
| Distance and atmospheric fade | Hooks at `4893F4`/`4893F6` and the same places in the other face loops | Average corner depth, the Q14 fade, and the extended-distance state |
| Fog visibility | `textured_variant` in [engine_bridge.c](../src/render/engine_bridge.c) | `53E06E` and the fog flag at `579604`+20 |
| Bloom tagging | Untextured: `gp_native_material_draw_plain` with the scope opened by the shape bracket; textured: emission classified once when the texture is registered ([engine_texture.c](../src/render/engine_texture.c)) | Palette index of plain faces; the texture handle |
| Texture registration | `texture_for_draw` → `gp_engine_texture_register` | Texture record `5429E0` + 72 × index: owner handle at +0, slot at +0x44, binding at `5694D0` + 24 × slot + 8 |
| Material state | `gp_engine_textured_material_events` | The current and desired state words, opacity, blend words `5429B8`, `5796A0` |

All of these need values the lifted path already computes, so a native path can feed them directly. The only rule is ordering: each feature must see faces in the original order, because receivers, translucent faces and material transitions depend on it.

## Comparison design for a prototype

The prototype should keep the lifted routines as the oracle and add a run-time switch, for example `GP_NATIVE_MODEL=0`, so that one build can run either path, as `GP_SHADOW_BATCH=0` does for stage 3.

**1. Live per-call comparison (private oracle build).** Instrument the entries of `487988` and of `476A0C`'s calls into `489158` and `48866C`.

* Snapshot the guest pages the call can touch: the context block `53DE84`–`53E080`, the allocator words `800508`–`800674` and their blocks, the shape, vertex and face arrays, the vertex records at `[53E020]`, the texture records and slots, the light table, the viewport words `588AFC` and `5429D0`, and the opacity, fog and material words. Track writes with page protection (`mprotect`) and a fault handler, or by running with a write log in the runtime's store macro in the oracle build only.
* Run the lifted routine with the native bridge in "record" mode. Keep its guest writes, allocator cursor, nesting counter and reference counts, and the bridge's output: every `gp_render_draw_material` call with its vertices compared bit for bit as floats, its indices, material and visibility, every receiver-observer call, every haze-keep decision and every material event.
* Restore the snapshot, run the native path on the same input, record the same items, and compare per call. Then restore the lifted result so the game continues on the oracle's output.
* Report the first difference with the call's object, face and field. A pass is zero differences.

The project has done this before for the decoders, which matched on 6,946,816 x86-64 and 6,094,848 i686 live packets ([combined effects (reference)](HISTORICAL-REFERENCES.md#ref-554910fce687)). The existing original-routine fixtures (`tests/native_textured_variants_original.py`, `tests/native_linked_textured_original.py`) show how hash-pinned lifted routines can also be compiled into a randomised oracle for edge cases the routes do not reach: zero and negative depths, `INT_MIN`, extended-distance divisions, nested child objects and allocator exhaustion.

**2. Pictures.** Under the [optimisation rule](DEVELOPMENT.md#optimisation-rule) the expected difference is zero 8-bit steps and the bound is one. Compare against the current renderer with:

* the renderer fixture tests in CTest, including the legacy fixture;
* paused-frame demo replays on Missions 1, 4, 8, 16 and 28, as in the [stage 2 qualification (reference)](HISTORICAL-REFERENCES.md#ref-0666e0e633e1), at 1920 × 1080, with zero state differences at the end of each replay;
* on x86-64 and i686, at `OpenGLVersion` 1.4, 2.1 and 3.2 in a private INI, on NVIDIA and on Mesa llvmpipe.

**3. Timing.** Use [bench_shadows.py](../scripts/bench_shadows.py) with the [shadow route](../bench/shadow-mission1.txt), `GP_FRAME_LOG` and `GP_FRAME_PARTS=cpu`. Fly four flights per configuration in the order baseline, candidate, candidate, baseline, twice, for soft, hard and off shadows on both architectures, then one parts flight and one sampler flight per build. Whole-frame FPS on this route varies by up to about 6 % between flights because traffic differs, which is about the size of the expected saving. Judge the change by the `bridge` part, the sampler's world-pass categories and the saving per 1,000 draws, not by FPS alone. For the T43, add the build to a USB kit and run `sh play.sh bench-gp1`, comparing untimed run 01 with the previous kit.

Every automated check uses a private HOME and XDG tree, a copied INI passed explicitly, empty private saves, SDL dummy audio and a private offscreen display, as the [testing guide](TESTING.md) requires. Nothing reads or writes `build/GPoliceNative.ini`.

## Recommendation

**Proceed partially.** The saving is real and general: about a quarter of a busy workstation city frame's CPU, on both architectures and every renderer, with pictures that should stay identical. But it is spread across many routines, about half of it is in the bridge rather than the lifted arithmetic, and a complete replacement must reproduce a large amount of guest-visible state. Take the cheap, exact pieces first and decide on the rest with measurements.

| Step | Work | Effort (days) | Expected saving, x86-64 city (likely) | Gate to continue |
| --- | --- | ---: | ---: | --- |
| 1 | Oracle build and live per-call comparison harness; capture a corpus from the shadow and T43 routes | 4–6 | — | The lifted path replayed against itself shows zero differences |
| 2 | Per-model validated reads in the bridge: validate the vertex-record and face spans once per model or face list, then read them directly. Same bytes read, so exact by construction | 3–5 | 0.5–0.8 ms (i686 0.45–0.7) | Oracle and pictures identical; measured `bridge` saving at least 0.3 ms |
| 3 | Native transform and projection (`4875B8` formats 0–2, the projection in `489158`, the divisions in `487988` with the extended-distance hooks), still writing the same guest vertex records | 5–7 | 0.1–0.3 ms | Zero differences in vertex records and context fields |
| — | **Decision point.** Report steps 2–3, add a T43 run, and let the user choose whether to continue | — | — | — |
| 4 | Native per-face processing `489434` for textured faces, with a direct hand-off to the bridge that skips the `53E000` round trip and decode; other face types fall back to lifted code per face | 10–15 | 0.5–0.9 ms more | Zero differences across the corpus and randomised cases *(10 December 2026: built and measured in a harness; derived at 0.15–0.23 ms of the city frame because the bridge still decodes each face; not kept. See the [native face processing](FRAMERATE-REWRITES.md#rewrite-2--native-face-processing-measured-not-kept) section.)* |
| 5 | Linked faces `48866C`, `48D660`, `498430`, `48C264` | 6–9 | 0.1–0.25 ms more | As step 4 |
| 6 | Acceptance on both architectures, GL 1.4, 2.1 and 3.2+, replays, documentation, a T43 kit | 5–7 | — | All checks pass |

*(Later on 9 December 2026: step 1 is the [model-path oracle](FRAMERATE-REWRITES.md#rewrite-2--model-path-oracle), step 2 shipped as Rewrite 1's owner reads, and the first part of step 3, a native `4875B8`, is done and exact ([native model transform](FRAMERATE-REWRITES.md#rewrite-2--native-model-transform)). The projection in `489158` and the divisions in `487988` remain.)* *(Later still on 9 December 2026: the projection in `489158` was written and was exact, but it was slower than the lifted loop, because the two divisions a projected corner needs dominate both versions and an exact rewrite must keep them. It was not kept ([details](FRAMERATE-REWRITES.md#rewrite-2--native-corner-projection-measured-not-kept)). A fresh city profile of the current player puts the lifted per-face code at 0.61 ms and native code's reads of guest memory at 1.20 ms of an 8.24 ms profiled frame ([profile](FRAMERATE-REWRITES.md#city-profile-after-the-transform)); step 4's estimate of 0.5–0.9 ms stands.)*

Steps 1–3 take 12–18 days for about 0.6–1.1 ms on x86-64. All six take 33–49 days for the full 1.1–2.1 ms (likely 1.6). The effort figures assume the existing decoder, material and oracle infrastructure is reused, and they are estimates, not measurements.

**Risks.**

* *Guest-visible state.* About 100 absolute fields, the vertex records, texture reference counts, the nesting counter `541D64` and the allocator cursor must match after every call. A missed field may only show up as a rare gameplay or rendering difference much later in a mission.
* *Indirect dispatch.* `489434` reaches its callbacks through a function table, and child objects are drawn through a pointer in the shape. A native path has to recognise every target or fall back per face, without changing order.
* *Lift conventions.* Division by zero gives 0 in the port, not a fault; the native code must do the same, and the extended-distance divisions have their own saturation rules.
* *Hooks added later.* Any future native hook spliced into the lifted face loops, by the `integrate_*.py` scripts, has to be mirrored in the native path. Two implementations must be maintained while the oracle exists.
* *Measurement.* Flight-to-flight variation is about as large as the saving. Without per-part and per-draw measurements a real gain cannot be shown, and a small regression could be missed.
* *Attract demos and timing.* Demo playback depends on frame timing ([findings](ATTRACT-PLAYBACK-20261208.md)). A faster frame changes timing but not logic; the open intermittent demo 4 failure must not be confused with a regression from this work.
* *T43.* The laptop is where speed matters most and the least is known there. Its saving could be anywhere from 0.7 to 4.7 ms.

**Stopping criteria.**

1. Stop at step 1 if the oracle cannot make the lifted path agree with itself on replay, because then no comparison is trustworthy.
2. Stop or revert any step that shows a difference in pictures, guest writes, allocator state or emitted draws that cannot be explained and fixed within two working days.
3. After step 2, stop the programme if the measured `bridge` saving on the shadow route is below 0.3 ms a frame on x86-64, or below half the likely estimate on both architectures.
4. Do not start step 4 unless steps 2–3 together delivered at least 60 % of their likely estimate and the user decides the remaining 0.6–1 ms is worth about four more weeks.
5. If a T43 run shows the bridge and model path below 5 % of its city frame, give the laptop's remaining time to other work.

**What a native path cannot do.** It does not remove driver and GPU time, the 0.73 ms of texture uploads on the shadow route *(9 December 2026: the load frame, not city frames; see the [frame-rate gap assessment](FRAMERATE-GAP-ASSESSMENT-20261209.md#corrections-to-earlier-figures))*, vehicle-shadow receiver capture, the shadow pass, haze, bloom, SMAA or presentation, or the lifted traversal of the world and city cells. A larger gain on the busy city frame needs a different design: per-object GPU geometry, which the [structural options (reference)](HISTORICAL-REFERENCES.md#ref-f46056586bb9) found cannot be exact and would only suit an optional mode.

## Calibration microbenchmark

To check the speed-up assumption, a private harness compiled the lifted bodies of `4875B8` and `4C2414` (copied from the ignored lift into `.local`) with the release's lift definitions and the pinned runtime header `recomp_types.h`, against plain C doing the same integer work. x86-64 used `gcc -O3 -DRECOMP_LOCAL_REGS`; i686 used [tools/cc32 (reference)](HISTORICAL-REFERENCES.md#ref-5358401c7c19) with `-O3 -m32 -march=pentium-m -mtune=generic -mfpmath=sse -DRECOMP_LOCAL_REGS -DRECOMP_FLAT_MEMORY`, the release's i686 flags. Both ran on the workstation's AMD Ryzen 5 3600 with GCC 13.3.0. Outputs matched the lifted results exactly in every case.

| Measured, best of five | x86-64 | i686 |
| --- | --- | --- |
| Transform, format 1, 16 / 48 / 200 vertices: lifted ns per vertex | 7.48 / 7.42 / 7.18 | 6.89 / 6.40 / 6.13 |
| Native ns per vertex | 2.88 / 2.87 / 2.87 | 3.21 / 3.04 / 3.01 |
| Speed-up | 2.5–2.6 × | 2.0–2.1 × |
| Dot product `4C2414`: lifted / native ns per call | 6.95 / 1.02 (6.8 ×) | 11.1 / 1.04 (10.6 ×) |

Limits: this calibrates straight-line arithmetic in a tight loop with warm caches. It does not time the branchy per-face code, guest-memory latency in a real frame, or a Pentium M, whose ratio could differ. Hence the 50–75 % range rather than a single figure.

## Reproduction and limits

Private files are in `gp1/.local/native-model-assessment-20261209/` (ignored by Git):

* `dump_world.py`, `tree.py`, `parents.py` and `classify.py` read a sampler run directory and its `frames.csv`. For example, from that directory: `python3 -B classify.py ../shadow-batch-20261208/profile/64-soft-candidate city-turn,city-ahead --json out.json`, or `--flat` for the program-counter-only i686 samples. They follow the stage 3 analysis's method (2 ms a sample, `phase == game` frames of the named sections) and resolve symbols with `nm` from the profiled executable.
* `estimate.py` reads the JSON files and writes `estimate.json` with every category, fraction and result above.
* `lifted/` holds the lifted bodies of the traced routines, copied from the ignored `generated/` tree (disc-derived; do not publish).
* `bench/run.sh` builds and runs the calibration; results are in `bench/out/x86-64.txt` and `bench/out/i686.txt`.

The sampler flights themselves are described in the [stage 3 report](SHADOW-BATCHING-20261208.md#method). Limits of this assessment:

* No new flights were recorded. The figures are from one sampler flight per build and architecture, so traffic differences between flights are not averaged out; the per-1,000-draw column is the fairer comparison.
* The i686 world-pass figures are derived from x86-64 stacks and i686 self time, not measured by stack.
* Native-code samples are assigned by their nearest recognised function; a few small categories (for example mutex time inside checked reads) depend on that rule.
* The T43 figures are bounds derived from field per-call timings with a disputed call count. No T43 profile of lifted code exists.
* The fractions removed are assumptions, partly calibrated. They are what the prototype's step 2 and step 3 measurements would replace.
