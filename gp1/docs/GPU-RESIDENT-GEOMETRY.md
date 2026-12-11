# GPU-resident world geometry · assessment and plan, 11 December 2026

**Status.** This is an assessment and a plan. Nothing has been built, flown or timed for it. *(Later on 11 December 2026: stage A0 was built and flown, and passed its gate; stage A1's draw oracle was built and checked. See [stage A0 results](#stage-a0-results-11-december-2026) and [stage A1 progress](#stage-a1-progress-11-december-2026). Nothing has been timed.)* *(Later still on 11 December 2026: stage A1's resident path draws every city cell of the ordinary face loop without the lifted loop, behind `GP_RESIDENT_WORLD`, with byte-identical pictures, and was timed. See [the resident path](#stage-a1-resident-path-11-december-2026).)* Figures marked *derived* are arithmetic on the 11 December Max city profile ([frame rate at 1080p and 4K](FRAMERATE-4K-1080P-20261211.md)) and on earlier measurements; they are not measurements of a GPU-resident path.

**Request.** On 11 December 2026 the user asked: "assess where and how you would perform a rewrite for moving geometry to the gpu. record everything in documentation, then open a new thread and begin the rewrite". They also asked for this and the next thread to work on the `performance-rewrite` branch. This is Rewrite 3 of the [frame-rate gap assessment](FRAMERATE-GAP-ASSESSMENT-20261209.md#rewrite-3--gpu-resident-world-geometry-as-woj-does-it) and option D of the [structural options (reference)](HISTORICAL-REFERENCES.md#ref-f46056586bb9). The user's request is the go-ahead that the [rewrites guide](FRAMERATE-REWRITES.md#next-work) was waiting for.

## Contents

- [Summary](#summary)
- [What the city frame spends per face](#what-the-city-frame-spends-per-face)
- [What the graphics card receives today](#what-the-graphics-card-receives-today)
- [Where the world's geometry comes from](#where-the-worlds-geometry-comes-from)
- [Phase A: faces resident on the GPU, positions exact on the CPU](#phase-a-faces-resident-on-the-gpu-positions-exact-on-the-cpu)
- [Phase B: positions on the GPU](#phase-b-positions-on-the-gpu)
- [Why not the 9 December form](#why-not-the-9-december-form)
- [Expected effect](#expected-effect)
- [Stages, gates and effort](#stages-gates-and-effort)
- [How each stage is checked](#how-each-stage-is-checked)
- [How the optimisation rule is met](#how-the-optimisation-rule-is-met)
- [Questions stage A0 must answer](#questions-stage-a0-must-answer)
- [Stage A0 results, 11 December 2026](#stage-a0-results-11-december-2026)
- [Stage A1 progress, 11 December 2026](#stage-a1-progress-11-december-2026)
- [Stage A1 resident path, 11 December 2026](#stage-a1-resident-path-11-december-2026)
  - [The stack the loop leaves, later on 11 December 2026](#the-stack-the-loop-leaves)
  - [The bridge's stages, later on 11 December 2026](#the-bridges-stages)
  - [The switch on Extreme, i686 and the full route, later on 11 December 2026](#the-switch-on-extreme-and-the-full-route)
  - [The material memo and direct material words, later on 11 December 2026](#the-material-memo)
- [Source files](#source-files)
- [Reproduction and limits](#reproduction-and-limits)

## Summary

- **Where.** The world pass draws through two object routines:
  - the city cell routine `476A0C`, which takes **64 %** of the world pass in the Max city profile (7.76 of 12.18 ms a frame);
  - the model routine `487988`, which takes **29 %** (3.54 ms).

  Both fill a list of vertex records and then call the same face loops: `489158` for ordinary faces and `48866C` for linked faces. **The seam is that call.** The original set-up before it, which chooses the level of detail and fills the vertex records, keeps running as lifted code.
- **How, in two phases.**
  - **Phase A** keeps each shape's faces on the graphics card: corners, UVs, textures and static material. Each frame the CPU computes only each vertex's screen position, with the same C code that computes it now, plus the few per-face values that change with the frame. This removes the per-face bridge work (decoding, material bookkeeping, packing and guest reads) without changing a pixel. The same OpenGL inputs reach the same shaders, so pictures are identical by construction on every renderer.
  - **Phase B** would then move the position arithmetic into vertex programs. It cannot be shown exact in advance, so it is decided by pixel comparison after Phase A is measured.
- **Expected effect (derived).**
  - Phase A cuts about 35–45 % of the CPU work in a Max city frame, so the city frame rate rises by about 1.5 to 1.9 times.
  - Phase B could take the city frame towards the 9 December Rewrite 3 estimate, near WOJ's rates, if its picture check passes.
  - The unknown that decides both is how many objects can take the resident path. Stage A0 measures that first.
- **A correction to 9 December.** Rewrite 3 was called "not exact" because it assumed a world-space floating-point transform. Phase A keeps every vertex on the integer screen position the original computes, so that objection does not apply to it.
- **Effort (estimate).** Phase A 45–80 working days; Phase B 25–40 more, plus acceptance.
- **Where it stands, later on 11 December 2026.** Stage A0 passed its gate. In A1, the switch `GP_RESIDENT_WORLD` (off by default) draws every city cell without the lifted loop, through the bridge's per-face submission. It now also leaves the guest stack as the loop does. The oracle, captures and frame logs match the current path on both builds, at Max and Extreme and on the full route. Guest dumps at an equal pace differ only where flights of one build differ too. The work per Max city frame falls by 15 to 22 %. The resident buffers, which take on the per-face submission, are next ([results](#the-switch-on-extreme-and-the-full-route)). *Later still: resident faces reuse the last face's material events when their inputs and starting state are equal, checked hit by hit. On x86-64 the switch now saves 23 to 26 % of a Max city frame's work ([the material memo](#the-material-memo)).*

## What the city frame spends per face

The 11 December SIGPROF profile of the Max settings at 1080p, `city-turn` and `city-ahead` frames only, takes 14.09 ms of CPU a frame. The world pass `4718AC` accounts for 12.18 ms ([method](FRAMERATE-4K-1080P-20261211.md#the-city-frame-is-cpu-work-per-face)). By category:

| Work | ms a frame | Per face? |
| --- | ---: | --- |
| Bridge material bookkeeping and other bridge work | 2.95 | Yes |
| Bridge decoding (without reads) | 2.50 | Yes |
| Lifted face loop and face processing (`489158`, `489434`), their helpers and the Q14 dot product `4C2414` | 1.74 | Yes |
| Draw packing and stream submission | 1.26 | Yes |
| Vehicle-shadow receiver capture | 0.92 | Yes, for opaque faces |
| Driver (stream flushes and state) | 0.77 | Per draw |
| Checked guest reads | 0.75 | Yes |
| City-cell and object traversal, lifted, with helpers | 0.72 | Per object |
| Linked faces, lifted (`48866C`, `48D660`, `498430`) and helpers | 0.26 | Yes |
| Model set-up (`487988`, `48AC84`) and helpers | 0.20 | Per object |
| Texture registration, the lifted part of the textured callback | 0.11 | Per face, mostly trivial |

**By owner:**

| Owner | ms a frame |
| --- | ---: |
| City cell `476A0C`, ordinary faces | 6.99 |
| City cell, linked faces | 0.77 |
| Model `487988`, ordinary faces | 2.93 |
| Model, linked faces | 0.61 |
| Neither | 0.89 |

About 10.5 ms of the 14.09 is per-face work. The packet fit agrees: each 1,000 face packets cost about 1.2 ms at both sizes. A Max `city-ahead` frame at 1080p draws about 18,000 packets, and an Extreme one about 7,900 (derived from the fit).

## What the graphics card receives today

Every world face reaches OpenGL as a fan of `gp_render_vertex` records ([native_render.h](../src/render/native_render.h)). `checked_vertex` in [engine_textured_variants.c](../src/render/engine_textured_variants.c) fills them:

- **Position.** `x` is the projected integer `sx` plus the viewport origin. `y` is the origin minus `sy`. Both are whole pixels, computed by the original's integer projection.
- **Depth.** `depth` is the camera Z word plus the depth bias `53E010`, scaled by the model's depth scale. The bridge works this out in double precision and rounds it to float.
- **Reciprocal.** `reciprocal_w` is `1/depth`.
- **Texture coordinates.** `u` and `v` are the face's byte coordinates divided by 255.
- **Colour.** `rgba` is the face tint: the low bytes of `53E01C`, `53E00C` and `53E004`, which `489434` writes after lighting each face, with the opacity in alpha.

The scene vertex shader in [native_render.c](../src/render/native_render.c) then sets `w = 1/reciprocal_w` and turns the pixel position into clip space. The OpenGL 1.4–2.1 renderer receives the same records. The decoder's GPU variant keeps the unclamped projected position, and the graphics card clips at the screen edges.

**The consequence for this plan.** Any path that hands the same four position floats, texture coordinates and colour per corner to the same shader, in the same order and under the same state, draws the same pixels. It does not matter whether the topology is streamed or resident. That is the basis of Phase A.

## Where the world's geometry comes from

The source facts are from the lifted code in `gp1/generated` (`recomp_0074.c` for `476A0C`, `476DFC` and `47725C`) and the [native model path assessment](NATIVE-MODEL-PATH-ASSESSMENT-20261209.md#the-original-path-traced).

- **City cells, `476A0C`.** The draw routine for each city cell is called from the region walk `474794`. It calls:
  - `4871A8`: set-up from the shape record;
  - `476DFC` and `47725C`: vertex set-up. Each has two `imul` and two `idiv` instructions, and they read the camera words `535FFC`–`536054` and the projection words `53E05A`/`53E05C`;
  - `47762C`: writes the projection context `53DFA0`–`53E07E`;
  - then `489158` and `48866C`.

  `476DFC` fills a cell's vertex records from a per-frame lattice table at `5338B0`, in 16-byte entries. Each vertex is the difference of two lattice points: the cell's base point is subtracted, so the cell's vertices are relative to it. Each lattice entry also holds a projected position at +0x0C/+0x0E. `0x7FFF` marks a point not yet projected, and those vertices keep the "project me" flag `0x80` for the face loop. Which routine fills the lattice, and what `47725C` and `47762C` add, has not yet been traced ([stage A0](#questions-stage-a0-must-answer)). *(Traced later on 11 December 2026: [stage A0 results](#stage-a0-results-11-december-2026), question 1.)*

  The city path never calls the model transform `4875B8`. So the 9 December world-geometry survey, which watched only `4875B8`, measured models but not city cells.
- **Models, `487988`.** These are the queued objects and vehicles. Set-up reads the object's Q14 basis, position and Q8 scale and computes the projection terms with seven `idiv`. `4875B8` writes camera-space vertex records (natively since Rewrite 2, exactly). The survey found about 100–200 distinct shapes a run, nearly all reused from pass to pass, with 12 changing while in use in the attract demos.
- **The face loops.**
  - `489158` walks the face groups in stored order. A `0xFFFF` group entry is a child object drawn recursively. The loop projects each vertex the first time a face uses it, applies the distance fade and the native haze and fade hooks, and calls `489434` for each face.
  - `489434` decides the face's variant and back-face rejection *(later on 11 December 2026: there is no back-face test; [stage A0 results](#stage-a0-results-11-december-2026), question 3)*, lights it into the tint words, selects an animated texture frame through `4D4988`, and calls the drawing callback (`499138`, which enters the native bridge).
  - `48866C` is the separate path for edge-linked textured faces. *(Later on 11 December 2026: `48866C` is the face loop for cells that straddle a frustum plane, and it clips. This guide's "linked faces" means that loop; [stage A0 results](#stage-a0-results-11-december-2026), question 2.)*
- **Everything else** in the world pass is 0.89 ms a frame: the dome `4AA474`, sprites and effects, and the ground switch `gp_world_ground_near`. Phase A leaves it alone.

## Phase A: faces resident on the GPU, positions exact on the CPU

### The seam

A new integration script adds one branch before each call of `489158` in `476A0C` and in the `487988` family. It follows the pattern of [integrate_model_oracle.py](../scripts/integrate_model_oracle.py), which adds one branch at `4875B8`.

When the branch runs, the lifted set-up has already done three things:

- chosen the shape and level of detail;
- filled the context block `53DF34`–`53E07E`;
- written the vertex records at `[53E020]`.

The branch asks the resident path whether this object is eligible ([fallback](#fallback-to-the-current-path)).

- **If it is,** the resident path draws the object and writes the guest state the face loop would have left ([guest state](#guest-state-the-face-loop-leaves-behind)). The lifted call is then skipped.
- **If it is not,** the lifted face loop runs exactly as now.

Linked faces (`48866C`) keep the lifted path until stage A3. *(Later on 11 December 2026: these are the frustum-clipping loop's faces.)*

### What is uploaded once per shape

The shape cache is keyed by the shape record's address and a hash of its face data. It is rebuilt when the hash changes, as it did for 12 shapes in the demos. Each face's data is stored in its original order:

- corner count;
- each corner's vertex index and `u`, `v` bytes;
- texture record index, or the animation descriptor;
- variant flags (triangle or quad, flat or textured, translucent, fullbright);
- the static part of its material key.

Faces are fanned into triangles exactly as the decoder fans them: `0, i+1, i+2`. Texture coordinates go into a resident vertex buffer, with one vertex per corner, because a vertex shared by two faces usually has different coordinates in each. Index ranges go into a resident index buffer.

### What the CPU computes each draw

All of this is native C, and each piece reproduces what the current path computes from the same inputs.

- **Per vertex.**
  - Read the object's vertex records in one owner read.
  - Project the records still flagged `0x80` with the integer projection. Rewrite 2's native corner projection was exact on 14,000 faces in play and 34,483 random cases, and is kept privately ([section](FRAMERATE-REWRITES.md#rewrite-2--native-corner-projection-measured-not-kept)). It was slower than the lifted loop only because it worked one face at a time inside that loop.
  - Then convert with the decoder's own `checked_vertex` arithmetic. Positions, depth and reciprocal come out bit for bit as today, because it is the same code.
- **Per face, only what changes from frame to frame:**
  - back-face rejection *(later on 11 December 2026: none exists)*;
  - the depth-domain check;
  - the lighting tint (the Q14 dot product with the light table, the clamp and the `482180` mapping);
  - the animated frame (`4D4988`);
  - opacity;
  - fade, haze keep and fog visibility, through the existing native hooks.

  Rejected faces are left out of the index ranges. They draw nothing now either.
- **Material state.** The bridge runs a state machine per face (`gp_engine_textured_material_events`). Its output depends on the face's material key, the state it starts from and a handful of global words. Phase A memoises it per shape, start state and globals: the sequence of OpenGL state runs and the end state. It then commits the end state, so the material owner and its guest mirror at `57963C`–`579648` hold what they would after the last face. This is exact as long as the memo's key holds every input the state machine reads. The oracle checks that.
- **Streamed per corner.** Position (`x`, `y`, `depth`, `reciprocal_w`) and colour, 20 bytes. Texture coordinates come from the resident buffer.
- **Draws.** One draw per run of identical OpenGL state, in face order. That is the same merging `draw_packet` does today, so the draw count does not rise. Texture arrays could cut it further on OpenGL 3.0. They are a later option, and only if each layer's mipmaps prove byte-identical to the separate textures' mipmaps.

### Guest state the face loop leaves behind

The face loop and `489434` write renderer scratch state in guest memory ([table](NATIVE-MODEL-PATH-ASSESSMENT-20261209.md#guest-memory-and-allocator-effects)):

- the current face pointer `53E000`;
- the flags and count `53E048`/`53E04A`;
- the fade `53E070`;
- the tint words `53E004`–`53E00C` and `53E01C`;
- `53DF88`, `53DFB8`, `53DFBC`, `53DFC4`, `53E072`, `53E080` and `52A327`;
- texture reference counts, taken and released per face;
- for child objects, the allocator cursor `800644` and the nesting counter `541D64`.

Phase A writes the values the loop would leave after the last face, and treats child objects as ineligible. Stage A0 audits which of these fields original code reads later. The proof is the guest-memory dump (`GP_GUEST_DUMP_DIR`, `GP_GUEST_DUMP_PASSES`): with the fixed benchmark clock, every game pass must match the current path byte for byte. Only ranges that the audit shows are scratch rewritten before they are read may differ.

### Fallback to the current path

An object takes the current path, unchanged, when any of these holds:

- it has a child object;
- one of its faces is a variant the resident path does not yet handle;
- linked faces (until stage A3);
- any vertex lies outside the depth domain, or the original clips a face (stage A0 finds out whether `489434` ever does) *(later on 11 December 2026: it never does; a clipped cell goes wholly to `48866C`)*;
- the haze-keep or fade band reaches the object *(later on 11 December 2026: every city cell takes the fade step, and the A1 computation reproduces the fade word and the haze keep exactly, so this is no longer a fallback condition)*;
- an extended-distance division saturates;
- the object overlaps a vehicle-shadow caster's footprint (until stage A4);
- the material globals are outside the memo's recorded states;
- an oracle is checking the object.

A fallback object draws exactly as now. So the fallback share changes only the speed, never the picture. Its share is the main unknown, so the frame parts and a counter record it in every timed flight.

### Vehicle-shadow receivers

Receivers are captured today from the decoded opaque faces, in draw order (`draw()` in [engine_live_material.c](../src/render/engine_live_material.c)).

- **Stage A1** sends every object whose bounds overlap a caster's footprint to the current path, so receivers stay exactly as now.
- **Stage A4** captures them from the resident path's own corner data, for the overlapping objects only, in the same order and with the same depth layer.

### Every renderer

- **OpenGL 3.x:** the resident buffers are vertex buffer objects, drawn with the existing scene shader.
- **OpenGL 1.4–2.1:** they are vertex buffers where `ARB_vertex_buffer_object` exists, as on the T43's RV370, and client arrays otherwise. They are drawn through the existing legacy draw path.

No shader changes, so no system gets a different picture or a reduced path.

## Phase B: positions on the GPU

Phase B would move the per-vertex and per-face work of Phase A into vertex programs:

- the camera-space transform (or the lattice differences);
- the projection;
- the lighting tint;
- the fade and the back-face test.

The CPU would then send only per-object constants.

**What can be exact.** The original's integer arithmetic can be reproduced exactly in 32-bit floating point if every value is split so that no product or sum exceeds 2^24:

- an int16 coordinate becomes a high byte and a low byte;
- a 32-bit numerator becomes two halves;
- a truncating division becomes a reciprocal estimate, corrected with exact multiply-and-compare steps.

GLSL 1.30 integers make this simpler on OpenGL 3.x. The T43's R300-class vertex units are 32-bit floating point and support `FLR` in `ARB_vertex_program`, so the integer screen positions themselves could be bit-identical on every renderer.

**What cannot be guaranteed.** The float inputs after the integer steps are another matter:

- `depth` is computed in double precision on the CPU;
- `reciprocal_w` uses a correctly rounded IEEE division on the CPU;
- graphics drivers use approximate reciprocals and may fuse multiply-adds.

Those floats can differ by one unit in the last place. That can move a perspective-corrected texture coordinate across a texel boundary, or flip a depth tie, in isolated pixels. **Phase B therefore needs the rule's pixel comparison, and it may need the user's acceptance of explained differences.**

**Its gain.** Phase B removes the CPU's remaining per-vertex and per-face work and the per-corner streaming, about 1–1.5 ms of a Max city frame after Phase A (derived). The T43's vertex throughput for these programs has not been measured, and T43 testing is deferred.

**Recommendation.** Decide on Phase B with Phase A's measurements and a Phase B prototype's pixel comparison in hand.

## Why not the 9 December form

The 9 December description of Rewrite 3 had three parts:

1. Import each shape once in world space.
2. Draw it with a floating-point matrix per object.
3. Reimplement lighting, fade, LOD, decals and receivers in world space.

That moves edges by fractions of a pixel, so edge pixels change by far more than one 8-bit step, which fails point 1 of the [optimisation rule](DEVELOPMENT.md#optimisation-rule). It would also have to rebuild every per-face feature at once, before anything could be compared. Phase A keeps the pictures identical, takes the largest per-face costs first, and is checked one object at a time against the path it replaces.

## Expected effect

*Derived.* This applies the Max city profile's categories to what Phase A replaces. Each saving assumes 70–90 % of per-face work is on resident objects: the fallback share is unknown until stage A0.

| Work | Now (ms) | After Phase A, for resident objects |
| --- | ---: | --- |
| Material bookkeeping | 2.95 | Memo lookup and end-state commit per object: about 15 % remains |
| Decoding | 2.50 | One owner read and conversion per vertex instead of per corner |
| Lifted face loop and face processing | 1.74 | Native per-face values only |
| Packing and stream | 1.26 | 20 bytes per corner, written in one pass |
| Guest reads | 0.75 | One read per object |
| Receivers, linked faces | 1.18 | Unchanged until stages A3–A4 |
| Traversal, set-up, driver, everything outside the world pass | 3.6 | Unchanged |

The saving is about 5–6.5 ms of 14.09, or 35–45 % of the CPU work in a city frame. If the city frame's time falls in proportion to its CPU work, that is about **1.5 to 1.9 times the frame rate**:

| 1080p `city-ahead` | GP1 now | GP1 after Phase A (derived) | WOJ FrameQueue 1 |
| --- | ---: | ---: | ---: |
| Max | 43.6 FPS | about 65–80 FPS | 173.8 FPS |
| Extreme | 94.6 FPS | about 145–175 FPS | 369.0 FPS |

After Phase A, WOJ would still be about 2.1–2.6 times faster in the busiest city view. Two further steps would close more of that gap:

- **Phase B**, which removes most of the remaining per-face and per-vertex CPU work. The 9 December Rewrite 3 range, a city frame of about 1.8–2.6 ms, assumed all of it was gone.
- **The [render thread](FRAMERATE-4K-1080P-20261211.md#a-render-thread-now-and-after-a-gpu-resident-world).**

At 4K the graphics card's own effects set the pace in open views, as before.

## Stages, gates and effort

| Stage | Work | Gate to continue | Effort (days, estimate) |
| --- | --- | --- | --- |
| **A0 · Survey and audit** | Instrument `476A0C` and `487988`: objects and faces a frame, distinct shapes, and which fallback condition each object would meet. Trace the lattice, `47725C`, `47762C`, and near-plane and back-face handling in `489434`. Audit readers of the face loop's guest writes. List the material state machine's inputs | At least 60 % of the Max `city-ahead` faces eligible for A1, and no reader that needs per-face guest state | 5–8 |
| **A1 · City cells, ordinary opaque textured faces** | Shape cache, per-object draw, guest epilogue, switch `GP_RESIDENT_WORLD`, and a draw oracle `GP_RESIDENT_ORACLE`. Both renderers | Zero oracle differences, byte-identical route captures, identical guest dumps; the `bridge` part falls | 15–25 |
| **A2 · Models** | The `487988` family on the same seam | As A1 | 5–10 |
| **A3 · Linked, translucent and animated faces** | `48866C` through the same cache; translucent runs in order; animated frames | As A1, plus the attract demos and missions with decals | 10–15 |
| **A4 · Receivers** | Capture receivers from resident corner data | Identical shadow captures in all shadow tiers | 5–10 |
| **A5 · Acceptance** | Missions 1, 4, 8, 16 and 28 as in the [stage 2 qualification (reference)](HISTORICAL-REFERENCES.md#ref-0666e0e633e1); OpenGL 1.4, 2.1 and 3.2; x86-64 and i686; NVIDIA and llvmpipe; 1080p and 4K | Identical pictures everywhere; frame rate measured | 5–10 |
| **B · Positions on the GPU** | Prototype, pixel comparison, decision | User decision on any explained difference | 25–40 |

Phase A totals 45–78 days. Each stage ends with the documentation the project requires and a frame-rate comparison made with a same-player switch.

## How each stage is checked

- **Draw oracle (`GP_RESIDENT_ORACLE=1`).** For each eligible object, record what the current path sends to the renderer:
  - every vertex, as raw float bits;
  - indices, material and visibility, in order;
  - the end material state and the guest fields written.

  Restore the guest snapshot, run the resident path, record what it will draw, and compare. Stop at the first difference, naming the object, face and field. The pattern is the [model-path oracle](FRAMERATE-REWRITES.md#rewrite-2--model-path-oracle) and the comparison design in the [stage 4 assessment](NATIVE-MODEL-PATH-ASSESSMENT-20261209.md#comparison-design-for-a-prototype).
- **Random-input harness.** Shapes with random faces, flags and vertex records, including:
  - zero and negative depths;
  - `0x7FFF` lattice entries;
  - the extremes of int16;
  - nested child objects, which must be refused.

  Run them through both the decoder and the resident conversion, as `tests/native_transform_harness.c` did for the transform.
- **Guest state.** Dumps at every game pass of a fixed-clock route, with the switch on and off, must be equal outside the audited scratch ranges.
- **Pictures.** The same player with `GP_RESIDENT_WORLD=0` and `=1`, on the fixed-clock T43 route (`bench_shadows.py run --mode hard --step-ms 7`), captures compared byte for byte:
  - at 1080p and 4K;
  - in every anti-aliasing mode;
  - on both renderers and both architectures.

  Compare only flights whose mission start took the same number of frames ([why](FRAMERATE-REWRITES.md#the-picture-check)). The renderer fixtures in CTest must pass unchanged.
- **Speed.** Same-player A/B/B/A flights with the switch, `GP_FRAME_PARTS=cpu`, and a sampled profile. Plus the private `gp1/.local/framerate-4k-20261211/sweep.py` profiles at 1080p and 4K.

Every automated check uses a private HOME and XDG tree, an explicit private INI, private saves, silent audio and an offscreen display. None reads or writes `build/GPoliceNative.ini`.

## How the optimisation rule is met

| Point of the [rule](DEVELOPMENT.md#optimisation-rule) | Phase A | Phase B |
| --- | --- | --- |
| Same pictures | By construction: the same float inputs per corner, in the same order and under the same state, through the same shaders. Shown by the oracle and by byte-identical captures | Integer positions can be exact. The float inputs can differ in the last bit, so isolated pixel differences are possible. Shown or refuted by pixel comparison. Explained differences need the user's decision |
| Every system | The same C code and the same draws on OpenGL 1.4, 2.1 and 3.x and on both architectures. Ineligible objects fall back to the current path, which draws the same pixels | Vertex programs exist on every renderer the port supports, but must be checked on each. A driver that cannot run them keeps Phase A, which draws the same pictures, with the reason logged |
| General gain | Removes per-face CPU work that any processor pays | Moves work from the CPU to the graphics card. Weak GPUs, such as the T43's, must be measured when T43 testing resumes |

## Questions stage A0 must answer

1. Which routine fills the lattice at `5338B0` each frame, and what do `47725C` and `47762C` add to a city cell's vertex records?
2. Does `489434` ever clip a face, at the near plane or at the screen edges, or does it only reject? If it clips, those faces' objects fall back.
3. What is the back-face test? Is it on projected integers or on normals?
4. Are city cells lit? Does the light table (count at `525718`) change within a frame, for example with explosions?
5. Which of the face loop's guest writes does original code read later, outside the drawing path?
6. Which inputs does the material state machine read? These form the memo key.
7. At Max and Extreme `city-ahead`: how many objects and faces a frame, what share would be eligible, and how many draws would remain?
8. How are textures registered on first use (`texture_for_draw`), and how are bloom emission and plain-face palette tagging decided? Both must still happen in the same order for resident faces.

## Stage A0 results, 11 December 2026

Stage A0 was built and flown on 11 December 2026 in the `performance-rewrite` worktree. **It passed its gate.** At Max, 69.0 % of the face draws of a `city-ahead` frame come from city cells that stage A1 can take (the gate is 60 %). No code outside the drawing path reads the face loop's per-face guest writes.

### What was built

- **Hooks.** [integrate_resident_world.py](../scripts/integrate_resident_world.py) adds one call before and one after every lifted call of the two world face loops. It is run by [lift.sh](../scripts/lift.sh) after the model-oracle script and records its sites in [resident-world-integration.json (reference)](HISTORICAL-REFERENCES.md#ref-77f9d655a075).
  - Ordinary loop `489158`: from the city cell routine `476A0C` (call site `476DD6`) and from the model routines `487988` (`488084`, 19 lifted copies), `48E6C4` (`48EF4C`, 11 copies) and `48EF80` (`48F270`).
  - Clipping loop `48866C`: from the same routines (`476DAE`, `488063`, `48EF42`, `48F267`).

  The four hooks are in the [native hand-off manifest](../evidence/lifted-native-handoffs.json) with the `arguments` interface: they take the site and `eax` and return a value; they publish no registers. `gp_resident_world_faces()` returns 0, so the lifted loop always runs.
- **Survey.** [resident_world.c](../src/render/resident_world.c) counts, when `GP_RESIDENT_SURVEY=/absolute/file.csv` is set, one CSV row per game pass. For city cells and models separately it counts objects, entries, child objects, faces, corners and vertex records; what each face became at the bridge (entry `499138`, `499608`, `49B5E4`/`49B5F4`, plain polygons, clipped faces); lit, animated and environment-mapped faces; objects with vehicle-shadow receivers; distinct shapes and changes of a shape's face data; and the light table. It also counts the objects and faces stage A1 can take: an ordinary-loop object with no child, every face drawn through `499138`, no face dropped, and no receiver retained. Without the variable each hook is one flag test. `GP_RESIDENT_SURVEY_DEBUG=N` prints `N` city cells in detail.
- **Observers** in the bridge: `gp_native_engine_face_observer()` in [engine_bridge.c](../src/render/engine_bridge.c), called for every textured, flat and polygon-variant face ([engine_polygon_variants.c](../src/render/engine_polygon_variants.c)); a running count of retained receivers in [native_shadow_surfaces.c](../src/render/shadows/native_shadow_surfaces.c); and `gp_bench_section()` in [bench_input.c](../src/bench_input.c), the route section of the current frame.

### How it was flown

- **Players.** Built in the worktree from `cf81532` plus this work, with the same compilers and flags as the committed `02ddd9a` players. Before any change, both trees rebuilt `02ddd9a`'s players byte for byte: x86-64 `d6406c1e…`, i686 `ac7736e2…`. Survey players: x86-64 `c26508cd…` (first flights) and `b63195c4…` (with shape changes split by owner), i686 `703c0377…`.
- **Generated sources.** `gp1/generated` and `third_party/pcrecomp` were copied from the `shadow-gpu` worktree, whose `generated` matches this branch's integration scripts. The main checkout's copy carries `fidelity`'s cockpit-shadow hooks in `recomp_0050.c` and was not used.
- **Route.** `bench/t43-mission1.txt` through `scripts/bench_shadows.py run --mode hard --step-ms 7` (fixed game clock), 1920×1080, SDL offscreen on NVIDIA EGL, dummy audio, CPUs 3–5 and 9–11, a private HOME, XDG tree, saves and INI for each flight. Max is the private sweep's `max` case (hard shadows plus the Max options); Extreme is its `P-extreme` case. The shorter flights used the route's sections up to `city-ahead`.
- **Disc.** English PC OEM v1.19.2 prepared image `26102bf8…`.

The game ends two engine passes for each presented frame on this route, one without a world. Averages below are per world pass, which is per presented frame.

### Answers to the eight questions

1. **The lattice and the cell's vertices.**
   - `476248`, called from `47262F` in the world pass, fills the lattice at `5338B0` once a frame. It is a 17×17 grid of 16-byte entries: camera-space X, Y and Z dwords at +0, +4 and +8, and the projected `sx`, `sy` words at +0x0C and +0x0E, with `0x7FFF` when Z is not in front. It copies corner entries from a table at `533670`, interpolates the edges and columns with `476548` and `4765DC`, and projects each point (an `imul` by the words at `53E05C`/`53E05E`, an `idiv` by Z, then `sar 1`).
   - `476A0C` picks near or far by distance against `[535FE4]` (the hook `gp_world_ground_near`).
   - Near: `476DFC` builds 25 vertex records. Nine come from the lattice through the per-rotation maps at `51E134` and `51E195`, with the cell's base subtracted; each copies the projected position, or keeps the flag `0x80` (at record +0x1E) when the lattice point is `0x7FFF`. Ten subdivision midpoints are projected in place, and six are left flagged for the face loop. When `[536010]` differs from `[536050]`, all 25 are flagged.
   - Far: `47725C` is the 17-vertex analogue, with the map at `51E1A9`.
   - `47762C` runs only when the cell's flag `[ecx+1] & 1` is set. It tests the cell's bounding box against the view frustum. It returns "cull" when the box is wholly outside a plane. For each plane the box straddles, it appends the plane's bit and clip routine (`4C2570`, `4C270C`, `4C28B0`, `4C2A50`, `4C2D48`) to the lists at `[53DFAC]` and `[53DFB4]`, counts them in `53E04E`, and writes the plane offsets `53E074`–`53E07E` (`0x7FF8` means "not clipping").
2. **`489434` never clips.** After the vertex set-up, if `53E04E` is not zero, `4C3004` writes each vertex's outcode at record +0x14. When the outcodes' AND is non-zero, the cell is culled. When their OR is zero, `53E04E` is cleared and the cell goes to the ordinary loop `489158`. Otherwise `51DEC8` is set and the cell goes to `48866C`, which clips. So the plan's "linked faces" are the clipping loop, and a cell goes wholly to one loop.
3. **There is no back-face test** in `489158`, `489434` or the textured callbacks. `GL_CULL_FACE` is off in both renderers, so every face is drawn from both sides. `489434` only changes flags: bits `0x20` and `0x40` of `53E049` turn a textured or gouraud face into a flat one.
4. **City cells are lit, and their lights change from cell to cell.** Every city face in every flight had the lit flag `0x80`. `476A0C` copies the light table into the cell's context (`[53DF34]`, count `[525718]`) for each cell. Its hash changed on 1,041 of the 1,052 cells of a Max `city-ahead` frame. The records seen hold one light pointing straight down (0, `0x4000`, 0), type 1, colour `F8F8F8`, with an intensity word at +6 that differs per cell; the count was 1 to 3. So each face's tint must be computed each frame from its cell's lights. That is 16 faces of one to three lights a cell, the same arithmetic `489434` does.
5. **No reader outside the drawing path.** The private reader audit (`a0/readers.txt`) lists every lifted instruction that reads the face loop's scratch words: `53DF00`, `53DF20`, `53DF88`, `53DFB8`–`53DFC4`, `53DFDC`, `53E000`–`53E01C`, `53E048`, `53E04A`, `53E070`–`53E080`, `52A327`, `541D64` and `800644`. Every reader is a drawing routine that writes the word before reading it: the face loops, their helpers, the drawing callbacks, the other renderers, the allocator and the context save and restore. So the resident path need only leave each word as the last face leaves it. The A1 oracle checks those values on every object ([below](#stage-a1-progress-11-december-2026)); the guest-dump comparison is still to come.
6. **Material state machine inputs** (`gp_engine_textured_material_events` in `textured_variant`): the entry, the vertex count, the owner's current and desired state words, the bound device texture token and the slot link's token, byte 1 of the texture record's +4 word, byte 2 of the texture object's +4 word, the words `579604`, `579608` and `5796A0`, the owner's alpha state, the blend words `5429B8`–`5429C4`, and the owner's applied state. Its result is committed to `57963C`–`579648`. Fog visibility comes from `579618` and the fade word `53E070`. These form the memo key.
7. **Counts.** Per world pass, x86-64, full route:

   | | Max `city-turn` | Max `city-ahead` | Extreme `city-turn` | Extreme `city-ahead` |
   | --- | ---: | ---: | ---: | ---: |
   | Face packets in the frame log | 11,635 | 24,476 | 4,003 | 5,388 |
   | Face draws from the two face loops | 11,525 | 24,374 | 3,894 | 5,286 |
   | City cells, ordinary loop | 491 | 1,052 | 236 | 338 |
   | Their faces | 7,858 | 16,837 | 1,366 | 1,827 |
   | City cells, clipping loop / faces | 63 / 621 | 82 / 864 | 53 / 274 | 67 / 318 |
   | Models, ordinary loop / faces | 186 / 2,427 | 441 / 5,810 | 129 / 1,835 | 181 / 2,690 |
   | Models, clipping loop / faces | 57 / 619 | 58 / 863 | 52 / 541 | 46 / 612 |
   | **Faces A1 can take** | 7,856 | 16,824 | 1,310 | 1,736 |
   | **Share of the face draws** | **68.2 %** | **69.0 %** | 33.6 % | 32.8 % |
   | Distinct shapes in the pass | 41 | 76 | 41 | 48 |

   The i686 survey player gave the same counts on the shorter route (`city-ahead` 16,823 of 24,373, 69.0 %). City objects drawn through the ordinary loop never have children, and every city face goes to `499138`. A1 would leave about 7,550 of the 24,374 Max `city-ahead` face draws on the current path: city clipping faces 864, models 6,673, and 13 faces in the cells that hold receivers. How many OpenGL draws the resident faces need depends on the material runs, which A1 measures.
8. **Textures and tagging.** A texture is registered on its first draw: `texture_for_draw` → `ensure` → `register` in [engine_texture.c](../src/render/engine_texture.c) decodes and uploads it, classifies its bloom emission by an exact image match, sets its smoke flag and bumps the resource generation. Emission is a property of the texture, so draw order changes only the upload order and OpenGL names. The plain-face palette tag applies only to untextured faces inside a shape bracket. Resident faces must still resolve each face's texture identity in draw order. In the guest, `47F888` moves each face's texture to the head of the cache list at `[532D58]` and marks it used; the resident path must repeat that, in face order.

**Shapes.** On the route, no city shape's face data changed under one shape address (0 changes in about 2 million cell draws). Model shapes changed often (537,000 times by the end of `city-ahead`), so stage A2 needs a different cache key.

**Fade and haze.** Every city cell has the object flag that runs the per-face fade step (`[edi+2] & 4`). At Max no city face was faded or hazed: with the radial haze active the fade word stays `0x4000`. At Extreme, the original fade band drops some faces (1,827 faces met, 1,782 drawn a `city-ahead` frame).

**Gate decision.** Passed: 69.0 % of the Max `city-ahead` face draws are eligible (gate 60 %), and no reader needs per-face guest state.


## Stage A1 progress, 11 December 2026

Stage A1 began the same day. **Its first piece is done: the per-object computation and its draw oracle, with zero differences.** Nothing draws through the resident path yet, and nothing is timed.

### What exists

[resident_world_draw.c](../src/render/resident_world_draw.c) holds the computation the resident path will run. For a city cell about to enter the ordinary face loop (`489158` from `476DD6`), it works out, before the loop runs and without writing guest memory:

- **The shape cache.** Each face's corner count, vertex indices, `u` and `v`, descriptor pointer, colour byte and flags, in entry order. The key is the shape record's address with the entry list, face table and entry count, and the entry is rebuilt when a hash of the face data changes. A shape with a child entry, more than 64 faces or a face of more than eight corners is refused.
- **Projection.** The vertex records still flagged at +0x1E are projected on a private copy, exactly as `489158` does it at `489296`–`48937B`: the camera X and Y words times the projection words at `53E05C` and `53E05E`, shifted, offset by `53DFD8` and `53DFC8`, divided by the depth plus `53E010`, then `sar 1`. Like the lifted `idiv`, a zero divisor gives 0. The record's +0x10 word and flag are written as the original writes them.
- **Fade and haze.** The fade step of `4893A9`–`489412`: the mean depth of four corners (a triangle repeats its last), the haze keep through the same native hook the lifted code calls (`gp_native_haze_keep_polygon`, which reads only depth words that projection does not change), and the fade word `53E070` through `gp_world_fade` or the original division. A face the haze drops is not drawn.
- **Lighting.** The lit path of `489434`, `48A037`–`48A584`: the Q14 dot product `4C2414` of the face normal with each light, the clamp, the light curve `482180` and the table at `51EB10`, the per-light colour sums, and the shade words `53E008`, `53E072` and `53E080`. It follows the private native `489434` candidate of 9 December, whose random-input harness found no difference from the lifted routine, without that candidate's register and stack bookkeeping.
- **Corners.** Each corner's `gp_render_vertex` comes from `gp_engine_textured_corner()`, a new entry point in [engine_textured_variants.c](../src/render/engine_textured_variants.c) that runs the decoder's own `checked_vertex` on a 32-byte record. So positions, depth, reciprocal, `u`, `v` and colour come from the same code the bridge runs.
- **Texture and visibility.** The texture object behind the descriptor, its record, slot, binding and owner handle as the decoder reads them, the opacity and fullbright of the callback the flags select (`[525680]` or `[5256B0]`), and the bridge's fog visibility.
- **End state.** The projected vertex records and the words the loop leaves: `53DF00`, `53DF20`, `53DF88`, `53DFB8`, `53DFC4`, `53DFDC`, `53E000`, `53E004`, `53E008`, `53E00C`, `53E01C`, `53E048`, `53E04A`, `53E070`, `53E072` and `53E080`.

An object is left to the lifted loop, and counted by reason, when its context selects the `48F2DC` lighting path (`[53E050] & 3`), it has more than five lights, a child, a vertex index past its records, a face outside the lit opaque textured path, a callback that is not a textured bridge entry, a tagged descriptor (`47F8B8`), or a corner outside the depth domain. On the flights below no city cell met any of them.

### The draw oracle

`GP_RESIDENT_ORACLE=1` runs the computation for every city cell of the ordinary loop and then lets the lifted loop run. The bridge hands each decoded textured face to the oracle (`gp_native_engine_decoded_observer()` in [engine_bridge.c](../src/render/engine_bridge.c)), before the material step and the draw. The oracle compares, face by face and in order:

- the entry and texture object;
- the vertex and index counts;
- every vertex, byte for byte;
- the texture record, slot state, binding and owner handle;
- opacity, fullbright and fog visibility.

It also checks that no face reaches the bridge through another entry, that no face is missing, and, when the loop returns, that the guest holds exactly the predicted end state. It prints the first twelve differences in full and running counts every 1,000 passes. It only reads: the lifted loop draws as before.

Results at 1920×1080 with the fixed clock. "City sections" is the route up to `city-ahead`; "full route" adds the climb, sky, dive, ground, level and forward sections. The counts are from the last line the oracle printed, at the last 1,000th game pass. A difference is printed whenever it happens, and none was.

| Flight | Player | City cells checked | Faces compared | Faces the haze dropped | Differences |
| --- | --- | ---: | ---: | ---: | ---: |
| x86-64, Max, city sections | `31cf2a52…` | 2,243,810 | 35,900,960 | 0 | 0 |
| i686, Max, city sections | `8d6a6a32…` | 2,780,810 | 44,492,960 | 0 | 0 |
| x86-64, Max, full route | `31cf2a52…` | 2,890,917 | 46,254,672 | 0 | 0 |
| x86-64, Extreme, full route | `31cf2a52…` | 1,193,950 | 6,378,176 | 157,388 | 0 |
| x86-64, Extreme, original haze (`GP_HAZE_MODE=original`), city sections | `6e3cbb1c…` | 1,148,493 | 5,872,787 | 284,149 | 0 |

No city cell was declined in any flight. With the radial haze on, as in both presets, the fade word stays `0x4000`, so the first four flights never reached the fade division. The last flight turns the radial haze off with the developer variable `GP_HAZE_MODE=original`, so the original fade band applies: 1,319,031 of its faces were faded, and all matched.

**Pictures.** Nothing draws through the new code, and the hooks return 0. The instrumented player drew byte-identical world frames with the oracle off and on. Against the baseline it drew the same draws, triangles, packets and shadow casters in every frame of the city sections. A byte comparison across the two builds is still outstanding, because their mission starts kept to different frame counts. The [record](DEVELOPMENT.md#resident-a0-a1) has the details.

### What remains for A1

*[As listed earlier on 11 December 2026. The guest side effects, the switch and the checks with it were done later that day, and the list is superseded by the one [below](#what-remains-for-a1-after-the-resident-path).]*

- **Drawing.** Resident buffers on both renderers, per-object streamed corners, one draw per run of identical state, and the switch `GP_RESIDENT_WORLD` (off by default until accepted).
- **Material memo.** The state machine's runs and end state per shape, start state and globals, committed to the owner and `57963C`–`579648`. The oracle does not yet compare material state.
- **Guest side effects per face.** The texture reference taken and released around each callback, the cache-list move and used mark of `47F888`, `4707BC` and `471174`, and the exact back-edge count with any hand-over that falls due inside an object.
- **Receivers.** A test that sends an object whose bounds meet a vehicle-shadow caster's footprint to the current path.
- **Checks.** Byte-identical route captures with the switch on and off, identical guest dumps, the random-input harness, and the `bridge` frame part measured with a same-player switch comparison.

## Stage A1 resident path, 11 December 2026

Later on 11 December the user asked this session to keep going. **The second piece of A1 is done: with `GP_RESIDENT_WORLD=1`, every city cell of the ordinary face loop is drawn without the lifted loop, and the pictures are byte-identical.** The switch is off by default. Nothing is committed or installed.

### What it does

When the city cell routine `476A0C` reaches its call of `489158` at `476DD6`, the hook `gp_resident_world_take()` in [resident_world_draw.c](../src/render/resident_world_draw.c) runs the computation of the [first piece](#what-exists). If it takes the object, the hook returns 1 and the lifted call is skipped. The resident path then does what the loop would have done, in the loop's order:

- **Each face goes to the bridge's own submission.** The bridge's textured entry is split in two in [engine_bridge.c](../src/render/engine_bridge.c). `textured_variant()` decodes the face from guest memory as before, then calls `textured_submit()`: texture identity, material events, fog and the draw. The resident path calls the same `textured_submit()` through `gp_native_engine_textured_submit()`, with the predicted face and the fade word the loop would have left at `53E070` for that face. So a face reaches the renderer with the same vertices, texture, material state and fog as before. That holds on both renderers, and vehicle-shadow receivers are captured as now, because the capture is inside that draw.
- **The texture steps of `48A5F7`–`48A68C`.** For each face: `52A327` is cleared unless `[53E049] & 2`; the texture object `T = [P]` gains a reference (`[T-6]`) for the draw; `47F888` drops it; and `4707BC` moves `T`'s cache node (`T-28h`) to the head of the list at `[532D58]` (`471174`) and ORs the used mark `[51DE88]` into `T-7`. Then `52A327` is restored.
- **Back-edges at the loop's own points.** The lifted loop counts its loop back-edges and calls to lower addresses (`RECOMP_BACKEDGE`), and offers the machine to waiting guest threads every 65,536 of them. The path adds the same counts at the same steps, between the texture steps, so a thread that gets the machine finds the cache list, references and used marks as the loop would leave them at that back-edge. The counts are: one per null entry, one per corner, the light loop (one per light and one per call to `482180`), the shade loop (one per light), three around each face's callback, and one per entry.
- **The end state.** After the last face, the projected vertex records and the scratch words are written as the loop leaves them. A hand-over inside an object finds earlier values in them, which the [A0 reader audit](#stage-a0-results-11-december-2026) allows: every reader is a drawing routine that writes them first.
- **Registers.** A texture's first draw registers it, and registration calls guest code (`47F8B8`) on the guest stack. So the hook now publishes the lifted registers before it runs (handoff type `publish` in [lifted-native-handoffs.json](../evidence/lifted-native-handoffs.json), like the bridge's textured entry), and that guest code runs below the current stack pointer.
- **Fallback.** An object the computation declines runs the lifted loop unchanged. Every other call site still runs the lifted loop.

With both switches set, the oracle runs and the lifted loop draws. The A0 survey counts what reaches the lifted loops, so it is run with the switch off.

**What this piece is not yet.** Nothing is resident on the graphics card yet. Each face still goes through the bridge's per-face identity, material and batching steps, and its corners are sent every frame. This piece removes the lifted loop (projection, fade, lighting and the per-face guest calls) and the decoder, and it proves the hook, the guest epilogue and the fallback on which the resident buffers will stand.

### The oracle's new checks

- **Back-edges.** The computation predicts the loop's back-edges, and the oracle compares the prediction with the change in the counter across the call. It leaves out back-edges spent inside the bridge (a texture's first use runs `47F8B8` and its callees), which the resident path's own submission spends too. An object with a hand-over inside it is counted apart: the counter resets there, and other threads add to it while they hold the machine.
- **The texture cache list.** At the start of each object the oracle replays the path's texture steps on a private overlay of guest bytes, and after the loop compares every byte the replay touched.

### Checks

Max, the city sections, fixed clock, 1,920 × 1,080. Each switch flight also wrote guest dumps at game passes 2,000, 5,000 and 7,000, and the bloom pass's world-frame captures at frame 1,800.

| Check | Player | Result |
| --- | --- | --- |
| Oracle, x86-64 | `e81c1098…` | 2,780,810 city cells, 44,492,960 faces: no face, end-state or back-edge difference; 8,764 objects with a hand-over inside were not compared for back-edges. The cache-list replay differed in 7 objects, all in the first game pass, where a texture's first use runs `47F8B8` inside the loop |
| Oracle, i686 | `e750eb86…` | The same 2,780,810 city cells and 44,492,960 faces, with the same results: no face, end-state or back-edge difference, and the same 7 first-pass cache-list cases. 8,778 objects with a hand-over inside were not compared for back-edges |
| Switch on, x86-64 and i686 | `e81c1098…`, `e750eb86…` | All 2,780,810 city cells taken, none declined, 44,492,960 faces |
| Captures, x86-64 | `78d1f5be…`, `2ec3d83b…`, `e81c1098…` | Twelve flights, six with the switch off and six on. All seven whose mission start took 1,645 frames drew the same `world-after` (`ac7f7649…`) and emission buffers, and so did all five at 1,644 frames (`8cbf42a2…`). Both groups hold switch-off and switch-on flights of one player. The baseline `d6406c1e…` drew the same 1,645-frame capture, and the first piece's player `6e3cbb1c…` the same 1,644-frame one |
| Captures, i686 | `e750eb86…` | Six flights. Two with the switch off and two with it on started at 1,644 frames and drew the same captures; two more with it on started at 1,645 frames and drew the same as each other. Both are the x86-64 captures at those counts, byte for byte, the emission buffers included |
| Frame logs | all of the above | The same draws, triangles, packets, shadow casters and shadow groups in every city frame for every switch pair, and between the baseline and the switch on |

**Guest dumps.** They are not byte-identical. Two causes were found, and one small difference remains unexplained.

- **Run-to-run noise.** Two flights of the same player and switch already differ in about 50 bytes of the game image's data, in 70 to 80 heap bytes, and in thousands of bytes of two areas outside the main guest stack, `1000E120`–`1001011F` and `10521250`–`1052324F`. The comparisons below count only bytes that agree within both pairs and differ between them.
- **First attempt.** The first version added an object's back-edges after its last face. Hand-overs then fell after the object's cache-list moves instead of among them, and the dumps differed by 135,307 bytes: the texture cache manager's counters (`532D24`–`532D40`) and its heap. Taking the back-edges at the loop's own points removed those differences.
- **Speed.** The switch makes frames faster, and the audio, speech and 10 ms timer threads stay on the real clock (only `timeGetTime` is virtual, [BENCH-DETERMINISM-20261209.md](BENCH-DETERMINISM-20261209.md)). Without a pace, the dumps differed beyond the noise by 650 to 2,700 bytes. For example:
  - The radio-message timer `531778` is set to 7,000 ms when "Control to Alpha Wing: Follow the…" is shown and counts down 7 ms a frame until the voice line ends. At pass 2,000 it held 3,500 ms with the switch on and 3,003 with it off. A slower flight, the oracle's, held 2,506.
  - The texture cache list held the same 4,841 textures with the switch off and on, but five of them were in a different order. The slower flight's order differed from each of them by 12 and 14 textures.

<a id="guest-dumps-at-an-equal-pace"></a>
**Guest dumps at an equal pace.** To take speed out, a benchmark-only switch was added: `GP_BENCH_PACE_MS` ([BENCH-DETERMINISM-20261209.md](BENCH-DETERMINISM-20261209.md#fixed-clock)). It holds every gameplay frame to a fixed wall-clock time, so the real-time threads see the same time per frame in both builds. Four x86-64 flights at 50 ms a frame (player `d5eb6ef9…`), alternating switch off and on, all started at 1,645 frames. They drew the same captures (`ac7f7649…`) and the same frame logs.

- **Identical in all four flights at passes 2,000, 5,000 and 7,000:** the radio timer (2,002 ms), the texture cache list (4,839 textures, same order) and the main guest stack below the stack pointer.
- **What still differs beyond the noise:**

  | Area | Pass 2,000 | Pass 5,000 | Pass 7,000 |
  | --- | ---: | ---: | ---: |
  | The game allocator's data area, `8002A0`–`8003B0` | 4 | 4 | 3 |
  | The heap page `11B1A000` that state points into | 68 | 104 | 83 |
  | `10521000`–`10523FFF` (noisy run to run) | 374 | — | 263 |
  | `1000E120`–`1001011F` (noisy run to run) | 377 | — | 92 |
  | **Total bytes** | **823** | **108** | **441** |

- **The allocator.** The port reaches the game's own memory allocator at `4AA0D7` to allocate and `4BE0EA` to free. The free entry starts from a list of heap regions at `8001B8`, and the routines beside it (`4BED30`, `4BEE54`, `4BFC6C`) read and write `8003B0`. The word at `8003B0` points into the heap page above: to `11B1A2DC` with the switch off and `11B1A30C` with it on at pass 2,000, `11B1A33C` and `11B1A30C` at pass 5,000, and `11B1A24C` in all four flights at pass 7,000. Each build reproduces its own values, so this is not run-to-run noise.

**What this shows.** *Superseded later on 11 December 2026: the allocator log ruled out the audio thread, and the cause was the switch itself; see [The stack the loop leaves](#the-stack-the-loop-leaves).* At an equal pace the switch changes nothing that has been traced in the game's state, apart from a few words in the allocator's data area and up to 104 bytes of the heap page they point into.

- **The city path.** City drawing reaches the game's code only through the bridge's texture lookup (`47F8B8`). It is in the submission both builds share, so it runs at the same face in each. The decoder half the resident path skips calls no game code.
- **A likely cause.** The Miles sound emulation calls the game's stream-reading routine from the audio thread in real time ([mss.c (reference)](HISTORICAL-REFERENCES.md#ref-95eebe6b11da)). A frame's work still takes a different time inside each 50 ms, so that thread can reach the allocator before a main-thread allocation in one build and after it in the other.
- **Not yet shown** *(done later on 11 December 2026, below)*. The next check is a log of the allocator's calls, with the thread that made each one, in both builds. The same calls in a different interleaving would confirm it.

<a id="the-stack-the-loop-leaves"></a>
### The stack the loop leaves, later on 11 December 2026

**The last dump difference was caused by the switch, not by timing.** An original routine reads a word of stack it never writes, and the lifted loop and the resident path left different values there. The resident path now leaves the same 140 bytes below the call as the loop does. It also gives guest code called inside one of its faces the stack and registers the loop's callback would give it.

- **The allocator log.** A private build logged every call of 18 allocator routines (`4AA0D7`, `4BE0EA` and the routines they call), with its thread, caller and registers. In paced flights with equal start counts, the main thread made the same 9.49 million calls with the switch off and on: the same routine, caller and argument each time. The other threads made 23 to 27 frees in each flight. So the calls were not interleaved differently, and the audio-thread guess was wrong. The word at `8003B0` first differed after a call of `4BFC6C` from `471ED4`, with the same registers in both builds.
- **`4BFC6C`.** It keeps a 64-bucket cache at `800250`, hashed on a position's x and z, with entries of 2Ch bytes from `47046C` and evictions through `4704E0`, and it sets `8003B0` to the entry it uses. It compares an eviction stamp read from `[ebp+7Ah]`, a local it never writes: the word 32 bytes below its stack pointer on entry. That word holds whatever a deeper call left there earlier.
- **What it read.** A second log recorded that word at each entry. It was the same in each build's two flights. Between the builds it differed from the 488th call on, in 622 of 6,278 calls. With the switch off it held stack addresses pushed by the lifted loop's callees (`1051F578` in 530 calls, `1051F5DC` in 76, `1051F514` in 16). With the switch on it held other leftovers (`4` in 241 calls, `10D99C18` in 205, `105B0470` in 39, and others).
- **The loop's footprint.** With the oracle, `GP_RESIDENT_STACK_LOG=PATH` (a measuring mode, which changes guest state) fills the 4,096 bytes below each city cell's call with a pattern for game passes 6,000 to 6,009, and logs them after the loop. In 741 cells the loop wrote 134 of the 140 bytes below the call, and nothing deeper. Every word is accounted for:

  | Bytes below the call | Written by | What is left there |
  | --- | --- | --- |
  | 4–28 | the call and `489158` | its return address and the six registers it saves |
  | 32–48 | `489158`'s locals | the entry counter and the entry count, the last face's corner count, and the last projected corner's product and divisor |
  | 52–76 | `489434`, for the last drawn face | its return address and the six registers it saves; four depend on the fade path (depth or remainder, far plane, bias) |
  | 80–100 | `489434`'s locals | the last light's dot word, the last light word, the shape record and the light words |
  | 104–140 | `47F888`, `4707BC` and `471174`, after the last callback | return addresses, the texture object `T`, its cache node `T-28h`, `52A327` as `48A5F7` read it, and frame pointers |

- **What the resident path does now.** The computation writes these 140 bytes as the loop would, starting from the bytes there now, and the path writes them after the last face. A texture's first use makes the bridge call guest code (`47F8B8`) from inside a face's callback, below a stack that also holds that face's calls to `4C2414` and `482180`. So the computation also keeps, for each face, the six registers and the 140 bytes the callback finds. When the bridge calls guest code inside a resident face, a hook in [oem_runtime.c](../src/render/oem_runtime.c)'s `call_engine` gives that code this stack and these registers, with the stack pointer 104 bytes below the call. The path puts its own registers back after the face.
- **The oracle's new checks.** After each cell, the oracle compares the 140 bytes and checks that nothing changed from 140 to 1,024 bytes below the call. At each face's callback it compares the stack pointer, `eax`, the six registers and the 140 bytes. Player `4670aeb0…`, x86-64: 2,780,810 cells and 44,492,960 faces, with no difference in any of these. The 7 first-pass cells where a texture's first use runs guest code inside the loop showed the known cache-list differences, and 3 of them a changed byte below the footprint. The oracle does not predict that guest code; the resident path runs it.
- **Guest calls inside resident faces.** In each switch-on flight of the city sections, the hook ran 31 times, all within the first 1,000 game passes, where textures are first used.
- **Dumps at an equal pace.** Five x86-64 flights of `4670aeb0…` at 50 ms a frame (`run-a1h-paced.sh` and one more switch-off flight): three with the switch off and two with it on. One switch-off flight and both switch-on flights started at 1,644 frames and drew the same captures (`8cbf42a2…`); the other two switch-off flights started at 1,645 frames and drew `ac7f7649…`. Dumps are compared between flights with equal start counts. Bytes that differ within either build's pair (the two switch-on flights, and the two 1,645-frame switch-off flights) are left out as noise.
  - **The allocator and its heap page now match.** The word at `8003B0` was `11B19EB0` at pass 2,000 in all three 1,644-frame flights, and so on at passes 5,000 and 7,000. The heap page it points into no longer differs.
  - **Six bytes remain outside the two noisy areas, at all three passes, and neither comes from the switch.** The word at `505624` is a mission timestamp copied from the game clock `52CF40`. It held `1E3h` in all three switch-off flights and `1EAh` in both switch-on flights, 7 ms or one fixed-clock frame apart, but a switch-off flight of the earlier player (`a1g-off2`) held `1EAh` too. Five heap bytes at `1388FECC` differed in one switch-off flight from all four others.
  - **So at an equal pace, the switch leaves the game's state as the lifted loop does,** apart from what varies between flights of one build. The two areas `1000E120`–`1001011F` and `10521250`–`1052324F` still differ by several hundred bytes, as they do between any two flights.

### Timing

Workstation, Max, 1,920 × 1,080, fixed clock, the city sections. Each row is the mean of two flights with `GP_FRAME_PARTS=cpu`, flown off, on, off, on, with no captures or dumps. Times are milliseconds of work per frame. The bridge part includes the resident path's own computation and submission, and the engine part is the work outside the port's parts, which includes the lifted loop.

| Build | Section | Switch | Work | Bridge | Engine | Draw | Shadows |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| x86-64 | `city-turn` | off | 15.80 | 8.24 | 4.91 | 1.64 | 0.88 |
| x86-64 | `city-turn` | on | 12.19 | 6.37 | 3.17 | 1.63 | 0.88 |
| x86-64 | `city-ahead` | off | 30.79 | 16.82 | 9.51 | 3.36 | 0.96 |
| x86-64 | `city-ahead` | on | 22.96 | 12.83 | 5.73 | 3.33 | 0.94 |
| i686 | `city-turn` | off | 21.68 | 9.85 | 6.35 | 3.27 | 2.04 |
| i686 | `city-turn` | on | 17.57 | 8.06 | 4.05 | 3.27 | 2.03 |
| i686 | `city-ahead` | off | 41.94 | 20.08 | 12.31 | 6.79 | 2.61 |
| i686 | `city-ahead` | on | 33.16 | 16.26 | 7.34 | 6.78 | 2.60 |

- **Where the time goes.** The engine part falls by 1.7 to 5.0 ms: the lifted loop is gone. The bridge part falls by 1.8 to 4.0 ms: the decoder is gone, and so are most of the part timer's own clock reads, because the resident path times each city cell once instead of each face. Drawing and shadows do not change.
- **The timer's own cost.** The frame log's `timing_clock_ms` estimates it: on x86-64, 0.68 ms in `city-turn` and 1.44 ms in `city-ahead` with the switch off, and half that with it on. So the timed flights overstate the gain by that much.
- **Without the timer.** The picture and dump flights ran without frame parts, which gives the gain a player sees. Their work per frame:

  | Build | Section | Off | On | Saved | Speed-up |
  | --- | --- | ---: | ---: | ---: | ---: |
  | x86-64 | `city-turn` | 15.12 | 11.96 | 3.16 (21 %) | ×1.26 |
  | x86-64 | `city-ahead` | 29.17 | 22.34 | 6.84 (23 %) | ×1.31 |
  | i686 | `city-turn` | 20.53 | 16.92 | 3.61 (18 %) | ×1.21 |
  | i686 | `city-ahead` | 39.51 | 31.84 | 7.67 (19 %) | ×1.24 |

  Each of these flights wrote one capture, and the x86-64 flights also wrote three guest dumps. The means are over two flights a side, except four switch-on flights on i686.
- **Against the plan.** The plan's estimate for all of Phase A was 5 to 6.5 ms of a 14.1 ms Max city frame, about 1.5 to 1.9 times the frame rate. This piece saves about 3.2 ms of 15.1 ms in `city-turn` on x86-64, with models (A2) and the per-face submission (the resident buffers) still to come. The bridge part that remains, 12.8 ms in the timed `city-ahead` flights, holds the computation and the per-face submission; how it divides between them has not been measured. *(Measured later on 11 December 2026: [the bridge's stages](#the-bridges-stages).)*

<a id="the-bridges-stages"></a>
#### The bridge's stages, later on 11 December 2026

`GP_ENGINE_PERF=1` times each face's four bridge stages: decoding, texture identity, material events and the draw call, which includes the renderer's batching. The resident path also logs, every 1,000 passes, its computation and its drawing steps. Two x86-64 Max flights of the city sections with player `4670aeb0…` (`a1p`), one with the switch off and one on, give these whole-flight means per game pass (8,686 and 8,370 passes):

| Switch | Faces a pass | Decoding | Texture identity | Material events | Draw call | Total |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| off | 6,597 | 2.26 ms | 0.30 ms | 0.92 ms | 1.84 ms | 5.32 ms |
| on | 6,394 | 0.62 ms | 0.26 ms | 0.90 ms | 1.78 ms | 3.54 ms |

- **Per face,** identity takes 0.04 µs, material events 0.14 µs and the draw call 0.28 µs, the same with the switch on or off. Decoding falls from 0.34 to 0.10 µs a face because resident faces need none; what remains decodes the faces outside resident cells (models, linked faces and the rest). The switch-on count is lower because faces without indices are not timed on the resident path.
- **The resident path's own split:** the computation takes 0.65 ms a pass and the drawing steps 2.34 ms, a mean of nine 1,000-pass windows. So for resident cells the per-face submission costs about 3.6 times the computation that replaced the lifted loop.
- **What this means for the resident buffers.** They target the drawing steps: the per-face identity, material events and draw call of the resident faces, up to about 2.3 ms a pass in this flight. The computation, at 0.65 ms, is small beside them.
- **The timer's cost.** These flights read the clock five times a face. Their work per frame was 0.8 ms (`city-turn`) and 1.7 to 1.8 ms (`city-ahead`) higher than in untimed flights of the same player ([below](#the-switch-on-extreme-and-the-full-route)), with the switch off and on alike. So the stage times show the split, not amounts to subtract from the frame.

<a id="the-switch-on-extreme-and-the-full-route"></a>
### The switch on Extreme, i686 and the full route, later on 11 December 2026

Player `4670aeb0…` on x86-64 and `4139e949…` on i686, both with the [stack work](#the-stack-the-loop-leaves). Fixed clock, 1,920 × 1,080, a bloom-pass capture at frame 1,800, private HOME, INI and saves, offscreen with silent audio. Kit script `run-a1h-extreme-full.sh`.

**Oracle.** No cell was declined, and there was no difference in faces, end state, back-edges, the stack after each cell, or registers and stack at each callback:

| Flight | Cells | Faces | Hazed faces | First-pass list cases |
| --- | ---: | ---: | ---: | ---: |
| Max, city sections, i686 | 2,780,810 | 44,492,960 | 0 | 7 |
| Extreme, city sections, x86-64 | 1,148,320 | 6,002,532 | 153,796 | 10 |
| Max, full route, x86-64 | 2,890,917 | 46,254,672 | 0 | 4 |

The list cases all fell in boot passes 1 and 3, where a texture's first use runs guest code inside the loop; some of them also changed a byte below the footprint. The oracle does not predict that guest code, and the resident path runs it.

**Pictures.** Captures are compared between flights with equal start counts; `world-before` varies between any two flights and is left out, as before.

- **Max city sections, x86-64.** Two flights a side, all starting at 1,645 frames: identical `world-after` and emission captures (`ac7f7649…`).
- **Max city sections, i686.** The switch-off flights, one switch-on flight and the oracle flight started at 1,644 frames and drew `8cbf42a2…`, the x86-64 capture at that start count. The other switch-on flight started at 1,645 and drew `ac7f7649…`, the x86-64 capture at 1,645.
- **Full route, Max.** Both switch-off flights and one switch-on flight started at 1,645 frames and drew `ac7f7649…`; the other switch-on flight started at 1,644 and drew `8cbf42a2…`.
- **Extreme city sections.** The first two pairs never shared a start count: both switch-off flights started at 1,645 frames (`7512486c…`) and both switch-on flights at 1,644 (`7135ad0a…`). Four more flights of the final player `b0a9230d…` (`run-a1h-final.sh`) closed the gap. One switch-off flight started at 1,644 and drew `7135ad0a…`, like the switch-on flights. The other switch-off flight and both switch-on flights started at 1,645 and drew `7512486c…`, like the earlier switch-off flights.
- **Final players.** The final source adds only a check that the guest-call hook stages state for the thread drawing the face. Its x86-64 player `b0a9230d…` gave the same oracle results on the Max city sections: 2,779,868 cells and 44,477,888 faces with no difference, and 4 first-pass list cases. The capture at 1,645 frames was `ac7f7649…`. Its i686 player `524e914f…` drew `8cbf42a2…` with the switch on at 1,644 frames, made 31 guest calls, and its frame log matched an x86-64 switch-off flight.
- **Frame logs.** Every switch-off and switch-on pair had identical frame logs from the first `city-turn` frame, whatever its start count: about 2,830 frames in the city sections and 7,905 to 7,915 in the full route, which adds the climb, sky, dive, ground, level and forward sections. An x86-64 and an i686 flight matched too.

**Timing.** Work per frame in ms, without the part timer, the mean of two flights a side:

| Flights | Section | Off | On | Saved | Speed-up |
| --- | --- | ---: | ---: | ---: | ---: |
| Max city sections, x86-64 | `city-turn` | 15.13 | 12.08 | 3.04 (20 %) | ×1.25 |
| | `city-ahead` | 29.25 | 22.75 | 6.50 (22 %) | ×1.29 |
| Max city sections, i686 | `city-turn` | 20.70 | 17.61 | 3.09 (15 %) | ×1.18 |
| | `city-ahead` | 40.47 | 32.94 | 7.53 (19 %) | ×1.23 |
| Extreme city sections, x86-64 | `city-turn` | 7.20 | 6.66 | 0.54 (8 %) | ×1.08 |
| | `city-ahead` | 9.28 | 8.59 | 0.69 (7 %) | ×1.08 |
| Max full route, x86-64 | `intro` | 20.45 | 15.92 | 4.53 (22 %) | ×1.28 |
| | `city-turn` | 15.13 | 12.15 | 2.98 (20 %) | ×1.24 |
| | `city-ahead` | 29.26 | 22.86 | 6.40 (22 %) | ×1.28 |
| | `climb`, `dive`, `level` | 3.86 to 6.15 | 3.36 to 5.32 | 0.50 to 0.83 (13 to 14 %) | ×1.15 to ×1.16 |
| | `sky`, `ground`, `forward` | 1.58 to 1.82 | 1.60 to 1.80 | none | — |

- **Where it helps.** Wherever the city is drawn: the city sections, the intro's flight over the city, and the climb, dive and level sections. Sections with few city cells do not change.
- **Extreme** draws about a seventh as many city faces as Max, so it saves less, about 0.5 to 0.7 ms a frame.
- **What the stack work costs.** Four switch-on flights of the Max city sections, alternating the player from before the stack work (`d5eb6ef9…`) with the final player (`b0a9230d…`), on the same cores (`run-a1h-stackcost.sh`). The final player did 0.19 ms more work a frame in `city-turn` (11.94 → 12.13 ms) and 0.38 ms more in `city-ahead` (22.51 → 22.89 ms), about 1.6 % of the frame. The two flights of each player were within 0.22 ms of each other. That is about 6 % of the switch's gain, roughly 23 ns for each resident face drawn. It is the price of leaving the stack as the loop does: the computation now tracks the loop's registers and writes its stack words for every face, and keeps a copy of the callback's state for each face in case a texture's first use runs guest code. The resident buffers will restructure this per-face work, so it is left as it is for now.

<a id="the-material-memo"></a>
### The material memo and direct material words, later on 11 December 2026

The user asked to start the resident buffers and the material memo. A first measurement decided the order.

**Where a resident face's submission goes.** A private profiling build (`GP_SUBSTEP_PROFILE`, not kept in the source) read the processor's cycle counter between the steps of each resident face's submission in a switch-on Max flight of the city sections. Each step's figure below has the counter's own cost, about 10 ns, taken off; the means are over 4 to 8.6 million faces per 1,000 passes. The steps add up to about 0.3 µs a face; [the bridge's stages](#the-bridges-stages) gave a little more, with their own clock reads included.

| Step | ns a face |
| --- | ---: |
| Texture identity (memo) | 3 |
| Reading the material's OEM words through the checked owner reader (five reads) | 70 |
| Material events | 15 |
| Applying them | 0 |
| Committing the owner words to the guest mirror at `57963C` | 15 |
| Resolving the renderer material | 5 |
| Vehicle-shadow receiver capture (`world_observer`) | 75 to 90 |
| The renderer's packet checks (texture lookups, vertex and index validation) | 33 |
| Haze capture | 1 |
| Batching, with the flushes and OpenGL submission they trigger | 50 to 90 |
| The path's guest steps before and after the bridge (texture use count, cache list, `52A327`) | 10 |

- **The cheapest exact cut** is the material words and events: 85 ns of about 300, with nothing on the graphics card involved.
- **Receiver capture** belongs to stage A4: it must see every opaque world face in order until receivers come from the resident data.
- **Batching and submission** are what the resident buffers proper would change: each face's corners are copied twice, into the batch and then the stream.

**What changed.**

- **Direct material words.** The resident path passes the bridge a reader for the words a face's material events read (`gp_engine_material_words` in [engine_textured_material.h](../src/render/engine_textured_material.h)). The bridge calls it after the texture identity, so a texture's first use has run its guest code by then, and the reader copies the same bytes straight from guest memory, as the rest of the resident path reads it. The decoder path still reads through the checked reader.
- **Material memo** ([engine_bridge.c](../src/render/engine_bridge.c)). A face's material events depend only on their input words, and applying them sets state fields and counts transitions. So when a resident face's input words and starting state (every field but the transition count) equal those of the last face the memo saw, it takes that face's events, end state and result, and adds the same number of transitions. The owner words are still committed to the guest mirror for every face. `GP_MATERIAL_ORACLE=1` also runs the full step for every hit and stops on any difference.
- **A smaller clear.** Each predicted face's record is cleared only up to its corners. The corners are read only up to the face's count, which writes them, and the registers, stack and visibility are always written.

**Checks.** Players `ac130dc7…` (the memo with the full clear) and `b7796123…` on x86-64, `f32e723a…` on i686, the last two with the smaller clear. Fixed clock, 1,920 × 1,080, a bloom-pass capture at frame 1,800, private HOME, INI and saves, offscreen with silent audio. Kit scripts `run-a1m.sh`, `run-a1n.sh`, `run-a1v.sh` and `run-a1n-final.sh`.

- **Material oracle** (`GP_RESIDENT_WORLD=1 GP_MATERIAL_ORACLE=1`). With the switch on, every memo hit also ran the full step, and none differed in events, end state, transition count or result:

  | Flight | Resident faces | Memo hits | Share |
  | --- | ---: | ---: | ---: |
  | Max city sections, x86-64 | 44,477,888 | 35,378,697 | 80 % |
  | Max city sections, i686 | 44,492,960 | 35,391,293 | 80 % |
  | Extreme city sections, x86-64 | 6,002,532 | 3,382,744 | 56 % |
  | Max full route, x86-64 | 46,254,672 | 36,822,688 | 80 % |

  The first row used `ac130dc7…`, the others `b7796123…` and `f32e723a…`. Each oracle flight drew the capture known for its start count.

- **Draw oracle** (`GP_RESIDENT_ORACLE=1`), which checks the predicted faces, and so the smaller clear, against the lifted loop: on x86-64, 2,779,868 cells and 44,477,888 faces; on i686, 2,780,810 cells and 44,492,960 faces. Neither had a difference in faces, end state, back-edges, the stack after each cell or the registers and stack at each callback, apart from the known first-pass list cases (4 and 7).
- **Pictures.** Every flight whose mission start took 1,645 frames drew the same `world-after` and emission captures as before (`ac7f7649…` at Max), and every flight at 1,644 frames the same as before at that count (`8cbf42a2…`). That covers eight switch-off flights, the draw-oracle flight and nine switch-on flights at Max on x86-64; every switch-on flight happened to start at 1,645 frames. It also covers three i686 flights at 1,644 frames, an Extreme pair at 1,645 (`7512486c…`) and four full-route flights.
- **Frame logs.** Every switch-off and switch-on pair, and every flight of the player before the memo against one with it, drew the same draws, triangles, packets, casters and shadow groups in every frame: about 2,830 frames in the city sections and 7,924 on the full route.
- **Guest dumps at an equal pace** (50 ms a frame, dumps at passes 2,000, 5,000 and 7,000; `run-a1n.sh` and the lone `run-a1n-paced.sh`). Four switch-on flights of `b7796123…` started at 1,645 frames, as did one of its switch-off flights and two earlier switch-off flights of `4670aeb0…`, whose switch-off path is the same. Flights of one player and switch still vary in a few places, so those are left out as noise:
  - the mission timestamp at `505624` (1E3h or 1EAh, in switch-off and switch-on flights alike);
  - in one switch-on flight, the allocator word at `8007E0` and some heap bytes;
  - in one switch-off flight, a few words at `52D3EC`.

  Beyond that and the two areas that always differ run to run, the switch-on and switch-off dumps matched at all three passes. Three more switch-off flights started at 1,644 frames, with no switch-on flight of this player to compare. Two of them, flown beside other flights, read a second buffered keyboard record at `53B914` that no other flight read, so input timing can vary too when the machine is shared.

**Timing.** Work per frame in ms, without the part timer.

| Flights | Section | Before | With the memo | Saved |
| --- | --- | ---: | ---: | ---: |
| x86-64, switch on, the two players alternating, two flights each | `city-turn` | 12.16 | 11.53 | 0.63 (5.2 %) |
| | `city-ahead` | 22.95 | 21.56 | 1.39 (6.1 %) |
| i686, the same | `city-turn` | 17.38 | 16.69 | 0.69 (4.0 %) |
| | `city-ahead` | 32.87 | 31.37 | 1.50 (4.6 %) |

The players' frame logs were identical, on each build and between the two builds.

So the memo more than pays for the [stack work](#the-switch-on-extreme-and-the-full-route) (0.19 and 0.38 ms on x86-64). With it, the switch saves this much against the current path on x86-64. On i686, against the earlier round's switch-off means (20.70 and 40.47 ms), it would be about 19 and 22 %; that comparison spans two rounds, so it is approximate.

| Flights | Section | Off | On | Saved | Speed-up |
| --- | --- | ---: | ---: | ---: | ---: |
| Max city sections, x86-64, two a side | `city-turn` | 15.16 | 11.68 | 3.47 (23 %) | ×1.30 |
| | `city-ahead` | 29.46 | 21.74 | 7.72 (26 %) | ×1.35 |
| Max full route, x86-64, one a side | `intro` | 20.77 | 14.86 | 5.92 (28 %) | ×1.40 |
| | `city-turn` | 15.25 | 11.52 | 3.73 (24 %) | ×1.32 |
| | `city-ahead` | 29.50 | 21.54 | 7.96 (27 %) | ×1.37 |
| | `climb`, `dive`, `level` | 3.85 to 6.19 | 3.23 to 5.12 | 0.62 to 1.10 (16 to 19 %) | ×1.19 to ×1.23 |
| | `sky`, `ground`, `forward` | 1.59 to 1.80 | 1.58 to 1.77 | none | — |

- **Fewer hits on Extreme.** There 56 % of resident faces hit the memo (3,382,744 of 6,002,532), against 80 % at Max, so fewer consecutive faces share their material inputs. Extreme also draws 31 shapes against Max's 18; which input changes more often was not examined.
- **The other flights of this round** (Extreme and i686, one a side) ran beside flights on the other cores, so they are not used for timing.
- **The bridge's stages** (`GP_ENGINE_PERF=1`, one switch-on flight, compared with [the earlier one](#the-bridges-stages)). The material stage fell from 0.140 to 0.090 µs a face (0.90 to 0.59 ms a pass), clock reads included. The resident path's drawing steps fell from 2.34 to 1.98 ms a pass, and its computation stayed at 0.64 ms.
- **What is left a face.** After this, a resident face's submission is mostly receiver capture (75 to 90 ns), batching and submission (50 to 90 ns) and the packet checks (33 ns). Those are the work of stage A4 and the resident buffers proper.

### How the optimisation rule is met

1. **Pictures.** Byte-identical: the faces reach the renderer through the same submission with the same values, and every capture pair with equal start counts matched.
2. **Every system.** One path on x86-64 and i686, through the submission both renderers share. There is no reduced path, and a declined object runs the lifted loop.
3. **General gain.** It removes work every system does for each city face: the lifted loop's projection, fade and lighting, its per-face guest calls and the decoder. On the workstation the work per city frame fell by 18 to 23 % on both builds, without the part timer. The T43 is not measured; its testing stays deferred.

<a id="what-remains-for-a1-after-the-resident-path"></a>
### What remains for A1

- **Resident buffers.** Keep each shape's faces, `u`, `v` and textures in buffers on both renderers, stream the per-object corners, and draw one run of identical state at a time. This is where the bridge's per-face identity, material and batching work goes. *(Later on 11 December 2026: that work measured about 2.3 ms a pass in the resident cells ([the bridge's stages](#the-bridges-stages)). The per-face stack and callback-state work, 0.19 to 0.38 ms a Max city frame, belongs in the same restructuring.)*
- **Material memo.** The state machine's runs and end state per shape, which the resident buffers need. *(Later on 11 December 2026: a memo of the last face's material events now serves resident faces, with the words read straight from guest memory ([the material memo](#the-material-memo)). Runs per shape remain for the resident buffers.)*
- **Receivers.** Needed once faces stop going through the shared draw: send objects that meet a vehicle-shadow caster's footprint to the current path (A1) or capture from the resident data (A4).
- **Checks still to run.** The switch on Extreme and on the full route (the oracle covered their fade and haze on 11 December, the switch flights so far are Max city sections), the random-input harness, and a log of the allocator's calls by thread, to explain the last dump difference ([equal pace](#guest-dumps-at-an-equal-pace)). *Later on 11 December 2026 the allocator log was done and the difference explained and removed ([The stack the loop leaves](#the-stack-the-loop-leaves)), and the switch was checked on Extreme and the full route ([results](#the-switch-on-extreme-and-the-full-route)). The random-input harness remains.*
- **The switch's default.** It stays off until the user accepts the change.

## Source files

These exist today and are reused or read:

- [engine_bridge.c](../src/render/engine_bridge.c): `textured_variant`, the world view;
- [engine_textured_variants.c](../src/render/engine_textured_variants.c): `checked_vertex`, the decoder;
- [engine_live_material.c](../src/render/engine_live_material.c): draws and the receiver observer;
- [native_render.c](../src/render/native_render.c): `draw_packet`, stream flushes, the scene shader;
- [native_shadow_live.c](../src/render/shadows/native_shadow_live.c): the shape bracket and receivers;
- [world_options.c](../src/world_options.c): extended-distance divisions;
- [native_haze.c](../src/render/native_haze.c): the haze keep;
- [integrate_model_oracle.py](../scripts/integrate_model_oracle.py): the one-branch hook pattern.

Added on 11 December 2026 for stages A0 and A1:

- [resident_world.c](../src/render/resident_world.c): the face-loop hooks and the A0 survey (`GP_RESIDENT_SURVEY`);
- [resident_world_draw.c](../src/render/resident_world_draw.c): the A1 shape cache, per-object computation and draw oracle (`GP_RESIDENT_ORACLE`);
- [integrate_resident_world.py](../scripts/integrate_resident_world.py) and [resident-world-integration.json (reference)](HISTORICAL-REFERENCES.md#ref-77f9d655a075): the hooks around the face-loop calls;
- `gp_engine_textured_corner()` in [engine_textured_variants.c](../src/render/engine_textured_variants.c), and the world-view and decoded-face observer entry points in [engine_bridge.c](../src/render/engine_bridge.c).

Added later on 11 December 2026 for the [resident path](#stage-a1-resident-path-11-december-2026):

- in [resident_world_draw.c](../src/render/resident_world_draw.c): the resident path (`GP_RESIDENT_WORLD`), and the oracle's back-edge and cache-list checks;
- in [engine_bridge.c](../src/render/engine_bridge.c): `textured_submit()`, split out of `textured_variant()`, its entry point `gp_native_engine_textured_submit()`, and the submission observer the oracle uses to leave out the bridge's own back-edges;
- in [lifted-native-handoffs.json](../evidence/lifted-native-handoffs.json): `gp_resident_world_faces` publishes the registers;
- in [model_oracle.c](../src/model_oracle.c): the guest dump's log line gives the stack pointer;
- in [bench_input.c](../src/bench_input.c): the benchmark-only wall-clock pace `GP_BENCH_PACE_MS`.

Added later still on 11 December 2026 for [the stack the loop leaves](#the-stack-the-loop-leaves):

- in [resident_world_draw.c](../src/render/resident_world_draw.c): the 140 bytes below the call and each face's callback state, the oracle's checks of both, and the measuring mode `GP_RESIDENT_STACK_LOG`;
- in [oem_runtime.c](../src/render/oem_runtime.c) and [oem_resources.h](../src/render/oem_resources.h): `gp_oem_runtime_guest_call_hook()`, called before the bridge calls guest code.

Added later again on 11 December 2026 for [the material memo](#the-material-memo):

- in [engine_bridge.c](../src/render/engine_bridge.c): the material memo for resident faces, its oracle under `GP_MATERIAL_ORACLE`, and the material-word reader parameter of `gp_native_engine_textured_submit()`;
- in [engine_textured_material.h](../src/render/engine_textured_material.h): `gp_engine_material_words`, the words a face's material events read;
- in [resident_world_draw.c](../src/render/resident_world_draw.c): the reader, the memo's counts in the 1,000-pass log line, and the smaller clear of each predicted face.

Planned additions, to be named when they are written *(later on 11 December 2026: the first three exist; see [stage A1 progress](#stage-a1-progress-11-december-2026))*:

- a resident-world module in `gp1/src/render/` (shape cache, eligibility, per-object draw, guest epilogue, oracle);
- renderer entry points for resident buffers and streamed corner data on both renderers;
- an integration script for the hook before `489158`;
- tests: the random-input harness and the oracle replay.

## Reproduction and limits

- **Profile.** The category and owner tables come from `classify_city.py` in the private `gp1/.local/framerate-gap-20261209/`. It was run over the Max 1080p profile flight `gp1/.local/framerate-4k-20261211/flights/64-1920x1080/max-profile-1` with `CITY_ONLY=1` and sections `city-turn,city-ahead`: 1,418 frames, 14.092 ms of CPU a frame. The player was the installed x86-64 `9117507a…`, which carries the `fidelity` cockpit shadows and blur; neither touches the world pass. Disc: English PC OEM v1.19.2 prepared image `26102bf8…`.
- **Source reading.** The lifted routines are from the main checkout's `gp1/generated`, which is disc-derived and not committed. The bridge and renderer are from `performance-rewrite` at `cf81532`.
- **Limits.**
  - Every gain here is derived, and the fallback share is assumed.
  - The lattice, `47725C`, `47762C` and the clip behaviour of `489434` have not been traced. *(Traced later on 11 December 2026: [stage A0 results](#stage-a0-results-11-december-2026).)*
  - Neither phase has been prototyped. *(Later on 11 December 2026: A1's computation and oracle exist; nothing draws through them yet.)* *(Later still on 11 December 2026: the [resident path](#stage-a1-resident-path-11-december-2026) draws city cells through the bridge's submission; nothing is resident on the graphics card yet.)*
  - The T43 is not covered; its testing is deferred.
