# Traffic density frame rates · 9 December 2026

The user asked for the frame-rate cost of **Traffic Density** to be measured across flight states, resolutions and shadow settings, and for that cost to be reduced. This report covers the measurements, where the time goes, the four exact changes made on the branch `performance-rewrite`, the picture check the [optimisation rule](DEVELOPMENT.md#optimisation-rule) requires, and the measurements after the changes.

**Summary.**
- **Cost:** at 1920 × 1080, High traffic makes a frame 0.9–2.6 ms longer than Low traffic in the city and 0.02–0.44 ms longer outside it, depending on the shadow setting and architecture.
- **What cannot be removed:** most of the city cost is drawing about 480 more vehicles a frame and the original game's own traffic simulation. No exact change can remove that.
- **The changes:** four exact changes remove per-vehicle work that grew with traffic:
  - indexed lookups in place of linear searches;
  - a larger shadow-footprint cache;
  - the Medium shadow tier rejecting civilian traffic before reading it;
  - the cockpit hook testing the model before reading its switch.
- **Pictures:** all 30 comparable picture pairs were byte-identical, on both architectures.
- **Frame rates:** at 1080p the new players were faster in 94 of 96 configurations, by up to 0.20 ms a frame: 1–2% in the city and up to 7% outside it with Medium shadows. The other two differed by less than the spread between repeat flights.
- **Medium shadows:** with this tier, the extra cost of High traffic outside the city halved (x86-64 `sky` 0.18 → 0.10 ms).
- **The one slower result:** at 3840 × 2160 the graphics card limits the `ground` view. There the 32-bit player with High shadows measured 2.9% slower, in the first quarter of that section only ([below](#the-4k-ground-view)).

## Contents

- [The setting](#the-setting)
- [How it was measured](#how-it-was-measured)
- [What High traffic costs](#what-high-traffic-costs)
- [Where the time goes](#where-the-time-goes)
- [The changes](#the-changes)
- [Switch](#switch)
- [The picture check](#the-picture-check)
- [Measurements after the changes](#measurements-after-the-changes)
- [How the optimisation rule is met](#how-the-optimisation-rule-is-met)
- [What was not changed](#what-was-not-changed)
- [How to repeat it](#how-to-repeat-it)
- [Next work](#next-work)

## The setting

**Options → Graphics Setup → Traffic Density** offers Low, Medium and High; every named preset uses High. The native INI stores it as `[Graphics] TrafficDensity = low|medium|high` in `build/GPoliceNative.ini` (the legacy launcher's `build/GPoliceLegacy.ini`). The original game turns the choice into population caps of 20, 60 and 120 ground vehicles and as many air vehicles, and sizes its collision table from it ([original density assessment](TRAFFIC-DENSITY-20261106.md#what-low-medium-and-high-mean)). Nothing in this work changes those caps, the traffic logic or what is drawn.

## How it was measured

**Route.** [bench/traffic-mission1.txt](../bench/traffic-mission1.txt) (`ea1f9391…`) is the ThinkPad route [bench/t43-mission1.txt](../bench/t43-mission1.txt) up to the `ground` section, then `quit`. It waits for the city with `until-no-world` and `until-world`, then times four flight states while the craft hovers at Mission 1's start:

| Section | State | Length |
| --- | --- | --- |
| `city-turn` | Turning right across the city | 12 s |
| `city-ahead` | Level, buildings and traffic ahead | 8 s |
| `sky` | Nose raised, above the city | 10 s |
| `ground` | Nose lowered, looking down at the streets | 8 s |

**Method.** [scripts/bench_traffic.py](../scripts/bench_traffic.py) runs one [bench_shadows.py](../scripts/bench_shadows.py) flight per architecture, resolution, shadow mode, density and player. Every flight has a private HOME, XDG tree, empty saves and a private copy of the tracked INI template with only the listed settings changed, SDL dummy audio, and offscreen NVIDIA EGL with V-Sync off. Nothing reads or writes `build/GPoliceNative.ini`. Flights use the [recommended method](BENCH-DETERMINISM-20261209.md#recommended-method): the fixed game clock `GP_BENCH_STEP_MS=7` and pinning to one L3 cluster (`--cpus 3-5,9-11`). Flights of one player, density and architecture then draw the same frames, so the per-frame work columns (draws, triangles, packets, shadow casters) can be compared directly. Fixed-clock frame rates are their own series: compare them with each other, not with real-time flights. Densities run Low, Medium, High and, on even passes, High, Medium, Low, to cancel drift.

**Shadow modes.** `off` is Shadows Off (setting 0). `medium` and `high` are the Graphics Setup tiers Medium (3, the INI template's default: the player and mission vehicles) and High (4: every vehicle, civilian traffic included), with hard edges. `soft` is Extreme (5: High plus explosion debris) with six-pixel edges. The tiers are described in [SHADOWS.md](SHADOWS.md) and the [shadow settings](SHADOW-SETTINGS-20261103.md).

**Machine.** Ryzen 5 3600, GTX 1660 SUPER with NVIDIA 580.196.07, Linux Mint 22.2, kernel 7.0.0-44. English PC OEM v1.19.2 prepared image `26102bf8…` (OEM `GPOLICE.EXE` `7bfd6236…`).

**Players.** Baseline: the players installed before this work, `1cdfc3b0…` (x86-64) and `06d8f7a2…` (i686), built from `bf8d246` on `performance-rewrite`. Candidate: `4d0c0d17…` (x86-64) and `236e5354…` (i686), built at 16:08 from the working tree of `bf8d246` with these changes, by the checkpoint compiler's offline environment (digest `c3353a5b…`). The candidates were built after the last source change. At 19:03 the same build installed them as the players in `build` and `build32`, byte-identical ([record](DEVELOPMENT.md#traffic-performance)).

## What High traffic costs

*(Baseline players, one pass per configuration, 72 flights on each architecture.)* The table gives how much longer a frame is with High traffic than with Low, in milliseconds, at 1920 × 1080. Medium traffic costs roughly half as much.

| Section | x86-64 off | x86-64 Medium | x86-64 High | x86-64 soft | i686 off | i686 Medium | i686 High | i686 soft |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `city-turn` | +0.90 | +1.19 | +1.57 | +1.85 | +1.30 | +1.58 | +2.15 | +2.31 |
| `city-ahead` | +1.02 | +1.30 | +1.65 | +1.98 | +1.65 | +2.16 | +2.49 | +2.61 |
| `sky` | +0.02 | +0.17 | +0.28 | +0.33 | +0.05 | +0.21 | +0.40 | +0.44 |
| `ground` | +0.05 | +0.14 | +0.25 | +0.26 | +0.03 | +0.22 | +0.40 | +0.42 |

For scale, x86-64 at 1080p with Medium shadows runs `city-turn` at 173.6 FPS with Low traffic and 143.9 with High (5.76 → 6.95 ms), and `sky` at 587.7 and 534.7 FPS.

* **In the city** High traffic adds about 480 draws a frame in `city-turn` (1,673 → 2,149 with shadows off) and 530 in `city-ahead`. That is most of the cost with shadows off, and it is paid at every shadow setting.
* **Shadows add to it.** With the High and Extreme tiers, High traffic casts 33.7 shadows a frame in `city-turn` against 6.4 with Low. The Medium tier casts none from civilian traffic, yet with High traffic it cost 0.3 ms more than Off in the city on x86-64, and 0.09–0.19 ms more outside it on either architecture.
* **Outside the city** traffic costs almost nothing with shadows off, but 0.14–0.44 ms with them on, although no traffic shadow is drawn there (0 casters in `sky`, only the player's in `ground`).
* **Resolution.** The cost is CPU time. At 640 × 480 it is a little lower than at 1080p, because the 4:3 view draws fewer vehicles (347 more draws with High traffic in `city-ahead`, against 533). At 3840 × 2160 the GPU limits part of the frame: on x86-64 the `city-turn` cost falls to 0.31–1.20 ms because the GPU hides part of it, `city-ahead` stays near its 1080p cost, and the `ground` view is GPU-bound (214–246 FPS), where adding traffic did not lower the frame rate at all; it even rose slightly, which was observed but not investigated. i686, with more CPU time per frame, keeps close to its 1080p cost in the city at 4K.
* **i686** pays a quarter to two thirds more than x86-64 for the same work, as with every per-face cost in this port.

The full table, with every resolution, density and frame rate, is in the [evidence file (reference)](HISTORICAL-REFERENCES.md#ref-d8a532ab9c01).

## Where the time goes

**Frame parts.** One `--parts` flight per configuration (`GP_FRAME_PARTS=cpu`) split the x86-64 1080p frame, Low → High traffic:

| Section, shadows | bridge | draw | shadows | engine |
| --- | --- | --- | --- | --- |
| `city-turn`, Off | 2.17 → 2.54 | 0.83 → 1.05 | 0.13 → 0.14 | 2.20 → 2.57 |
| `city-turn`, Medium | 2.55 → 3.00 | 0.80 → 1.03 | 0.24 → 0.32 | 2.23 → 2.68 |
| `city-turn`, High | 2.56 → 3.01 | 0.81 → 1.05 | 0.35 → 0.82 | 2.27 → 2.78 |
| `sky`, Medium | 0.50 → 0.50 | 0.22 → 0.22 | 0.09 → 0.14 | 0.80 → 0.90 |
| `sky`, High | 0.50 → 0.50 | 0.22 → 0.22 | 0.11 → 0.25 | 0.81 → 0.95 |

`bridge` is the native engine reading and decoding the original game's draw lists, `draw` the OpenGL submission, `shadows` the vehicle-shadow pass and `engine` the original game's own code. In the city most of the traffic cost is the bridge and draw work for the extra vehicles, the per-face path that [Rewrite 2](FRAMERATE-REWRITES.md) addresses, and the original engine's own simulation. Outside the city, the traffic cost is in `shadows` and `engine`.

**Profiles.** Private 2 ms stack samples (never used for frame rates) of x86-64 1080p flights, High against Low traffic:

* *Outside the city, High shadows* (+0.26 ms): collecting offscreen shadow casters took +0.15 ms. Every frame it walks every vehicle model registered for shadows (54 with Low traffic, 134 with Medium, 254 with High, from a `--trace` flight) and, for each one not already drawn, reads its owner and source, refreshes its transform through the original routine at `47A59C`, and computes its stencil footprint. It examined 36, 108 and 220 models a frame. Animation visibility, which asks for each animated vehicle whether it may cast an offscreen shadow, took +0.10 ms; it found each vehicle by a **linear search of that registry**.
* *Outside the city, Medium shadows* (+0.13 ms): the same two paths (+0.06 and +0.06 ms), although Medium never casts from civilian traffic. Its owner test, which rejects civilian vehicles, ran **last**, after the source reads and the transform refresh had been paid.
* *In the city, High shadows* (+1.66 ms): the world pass and model drawing +1.0 ms, the driver +0.38 ms, the shadow work +0.42 ms (collection 0.18, stencil footprints and submission 0.21). Each vehicle's footprint was cached by pose, but the cache held 128 poses, fewer than the vehicles tested each frame, so it was emptied and refilled every frame. The caster table found a vehicle by scanning all 256 entries, several times per vehicle per frame.
* *Every model drawn* also called `getenv("GP_COCKPIT_EXTENSION")` before testing whether the model was a cockpit at all: most of `getenv`'s extra 0.024 ms a city frame with High traffic.

## The changes

All four are on by default, apply to every architecture and renderer, and change no result, only how it is found. `GP_CASTER_INDEX=0` turns the first three off ([switch](#switch)).

### 1. Model registry index

**What changed.** The registry of models that can cast shadows (`native_shadow_casters.c`) keeps its array, in creation order, which is the order casters are emitted. It now also has an open-addressed hash table from model address to position, at least twice the registry's capacity. Lookups (creation's duplicate check, removal, and animation visibility's search) use the table. Removal still shifts the later entries down to keep the order, then clears and refills the table in place; registration and removal are model lifetime events, much rarer than lookups.

**Why it is exact.** The table answers the same question as the linear search: the one live entry for a model, or none. Models are unique in the registry, so there is no "first match" to preserve. If the table cannot be allocated, lookups use the linear search.

### 2. Medium shadows reject civilian traffic first

**What changed.** At the Medium tier, `gp_native_shadow_caster_allowed` rejects a vehicle whose owning entity is ambient traffic (type `0x50066C`), whatever its shape. That test ran last. A new `gp_native_shadow_caster_excluded` applies the same owner test, and the tier tests outside enhanced shadows, before the source and pose are read, in both offscreen collection and animation visibility.

**Why it is exact.** The new test returns nonzero only when `allowed` would reject the model for every source (unit-tested for settings 0–6 with a civilian owner, another owner type, an owner of type 0 and an unreadable owner, each against three sources). The tests it moves ahead of only read guest memory, and the transform refresh comes after all of them, so the same models are refreshed and emitted, in the same order.

### 3. Vehicle-shadow caster index and pose cache

**What changed.** In `vehicle_shadows.c`:

* The per-frame caster table (256 entries, growing) is found by vehicle identity through an open-addressed index, maintained as identities enter and leave entries. `seen`, `player`, `owner` and `add` use it. A new identity still takes the oldest entry, found by the same scan as before.
* The stencil-footprint cache holds 512 poses instead of 128, and a 4,096-slot table remembers where a pose was last stored. A slot hit is used only after comparing the whole key (source vertices, vertex count, scale and basis); otherwise the full search runs as before.

**Why it is exact.** Nonzero identities are unique among entries, so the index finds the entry the scan finds. A pose's footprint depends only on its key, so a larger cache changes which footprints are recomputed, never their values. A stale or colliding slot only costs the full search. Without memory for the index, the scans serve every lookup.

**Memory.** About 55 KB more on x86-64 (poses 112 bytes each; slightly less on i686), in the one manager the game creates.

### 4. Cockpit extension tests the model first

**What changed.** `gp_cockpit_extension_draw` runs for every drawn model. It now reads the model's location and returns for anything other than the two cockpit interiors before checking `GP_COCKPIT_EXTENSION`, so `getenv` runs only for cockpit models.

**Why it is exact.** Both tests only read; their order does not change which models are drawn or how. The setting is still read every time, because the cockpit test switches it at run time.

**Source.** `src/render/shadows/native_shadow_casters.c` and `.h`, `native_shadow_live.c` (`caster_excluded`), `vehicle_shadows.c`, `src/cockpit_extension.c`. Tests: `tests/shadow_indexes.c` (`shadow-indexes` and, with `GP_CASTER_INDEX=0`, `shadow-indexes-linear`).

## Switch

| Variable | Values | Effect |
| --- | --- | --- |
| `GP_CASTER_INDEX` | `0` | Restore the linear registry and caster scans, the full pose search for every footprint, and the late Medium-tier rejection. Read once, at the first lookup. For comparisons only; not a player setting and never read from or written to an INI |

The 512-pose cache size and the cockpit test order are not switched: neither can change a result, and the picture check below compares them against the baseline player.

## The picture check

**Flights.** The optimisation rule asks for a pixel comparison against the previous code. There were 36 untimed flights of the timing route:
- **Settings:** High traffic, 1920 × 1080, fixed clock, pinned.
- **Groups:** twelve groups of three: two architectures × three shadow modes (Medium, High and soft) × two capture frames. The capture frames are world frame 1,800, in `city-turn` with traffic passing below, and 4,000, in `city-ahead`.
- **Sides:**
  - `base` is the baseline player;
  - `cand-on` is the candidate with its defaults;
  - `cand-off` is the candidate with `GP_CASTER_INDEX=0`.
- **Captures:** the bloom capture (`GP_BLOOM_CAPTURE_DIR`, `GP_BLOOM_CAPTURE_FRAME`) wrote each flight's world frame before bloom (`world-before.ppm`), the 8-bit and floating-point emission buffers (`emission.ppm`, `emission.pfm`) and the final frame (`world-after.ppm`).

**Comparing only flights that start together.** A capture counts world frames from launch. Mission 1's start takes 1,644 or 1,645 game frames before `city-turn`, unpredictably, so two flights draw the same picture at the same frame only when they share that count. The comparison therefore pairs only flights with the same start count.

**Result.**

| Pairs | Count | Result |
| --- | ---: | --- |
| Comparable (same start count) | 30 | **Byte-identical** in all four images, with identical work columns (draws, triangles, packets, casters) for every frame |
| Not comparable (one side started a frame later) | 6 | Not compared |
| Different | 0 | — |

- **Baseline against candidate.** In eleven of the twelve groups the baseline was compared with at least one candidate side and matched it. In ten of them it matched the candidate with its defaults. The twelfth group is i686 soft at frame 1,800, where the baseline started a frame later than both candidate sides.
- **The six pairs that could not be compared** are in three 1,800-frame groups:
  - x86-64 Medium: `cand-on` started at 1,645 and the other two at 1,644;
  - i686 Medium: `cand-off` started at 1,644 and the other two at 1,645;
  - i686 soft: `base` started at 1,645 and the other two at 1,644.

  In each of these groups the other two sides were identical. Each side was also identical at frame 4,000 in the same mode.
- **One re-flight** of the x86-64 Medium `cand-on` side again started at 1,645. Further re-flights were stopped at the user's request.
- **Architectures:** where the two architectures share a start count, their images also match each other. For example, the 1,800-frame High images are `a00b39f1…` on both.

Because every comparable pair was identical, no difference needed explaining, and nothing approaches the rule's one-step bound. The comparison lists each group's start counts and image hashes; it is private (`.local/traffic-density-20261209/pictures/comparison.json`).

## Measurements after the changes

*(Timed 9 December 2026, 16:42–18:48. No other GPU or build work ran meanwhile.)*

**Flights.** The baseline and candidate players flew the same configurations in four comparisons, on both architectures:
- **1080p:** every shadow mode and density, two passes with the second in reverse order: 96 flights an architecture.
- **Other sizes:** 640 × 480 and 3840 × 2160, Medium and High shadows, High traffic, two passes: 16 flights an architecture.
- **Frame parts:** one `--parts` flight each at 1080p, High traffic, Medium, High and soft shadows: 6 flights an architecture.
- **Profiles:** two sampler flights of the x86-64 candidate.

Each frame rate below is the mean of the two passes. A change counts as measured when the two passes of one player do not overlap the two passes of the other.

### 1920 × 1080

Change in frame time, candidate minus baseline, with High traffic (negative is faster; the frame-rate change is in brackets):

| Section | x86-64 off | x86-64 Medium | x86-64 High | x86-64 soft | i686 off | i686 Medium | i686 High | i686 soft |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `city-turn` | −0.047 (+0.8%) | −0.115 (+1.7%) | −0.131 (+1.8%) | −0.060 (+0.8%) | −0.117 (+1.4%) | −0.164 (+1.8%) | −0.163 (+1.6%) | −0.150 (+1.5%) |
| `city-ahead` | −0.098 (+1.2%) | −0.100 (+1.1%) | −0.142 (+1.5%) | −0.112 (+1.2%) | −0.170 (+1.6%) | −0.189 (+1.6%) | −0.196 (+1.5%) | −0.165 (+1.3%) |
| `sky` | −0.002 (+0.1%) | −0.103 (+5.9%) | −0.054 (+2.8%) | −0.051 (+2.6%) | −0.020 (+0.9%) | −0.133 (+5.8%) | −0.063 (+2.4%) | −0.052 (+2.0%) |
| `ground` | −0.024 (+1.8%) | −0.091 (+6.0%) | −0.070 (+4.1%) | −0.044 (+2.5%) | −0.034 (+2.0%) | −0.131 (+7.1%) | −0.055 (+2.4%) | −0.051 (+2.3%) |

For scale, x86-64 with Medium shadows and High traffic went from 144.9 to 147.4 FPS in `city-turn`, 539.5 to 571.3 in `sky` and 621.1 to 658.5 on the `ground`. The i686 player with Medium shadows went from 106.4 to 108.2 FPS in `city-turn`.

Across all 96 configurations, the four sections × four shadow modes × three densities × two architectures:
- **Faster:** the candidate was faster in 94, with the passes apart in 86 of them.
- **The ten with overlapping passes:** eight were faster on average, by 0.12% to 1.3%.
- **The other two:** i686 soft `city-ahead` with Medium traffic (+0.039 ms) and i686 off `ground` with Medium traffic (+0.001 ms) were slower on average, but within the spread of their own repeats.
- **Low traffic:** with Low traffic, the candidate was faster by 0.003–0.153 ms, so the changes help every density, not only High.

How much longer High traffic makes a frame than Low, baseline → candidate:

| Section | x86-64 off | x86-64 Medium | x86-64 High | x86-64 soft | i686 off | i686 Medium | i686 High | i686 soft |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `city-turn` | +0.90 → +0.93 | +1.11 → +1.08 | +1.58 → +1.52 | +1.73 → +1.74 | +1.28 → +1.23 | +1.51 → +1.41 | +2.15 → +2.09 | +2.24 → +2.21 |
| `city-ahead` | +1.12 → +1.07 | +1.28 → +1.27 | +1.71 → +1.64 | +1.82 → +1.79 | +1.66 → +1.57 | +1.86 → +1.76 | +2.47 → +2.41 | +2.51 → +2.50 |
| `sky` | +0.04 → +0.06 | +0.18 → +0.10 | +0.28 → +0.26 | +0.29 → +0.27 | +0.06 → +0.06 | +0.20 → +0.10 | +0.42 → +0.38 | +0.41 → +0.39 |
| `ground` | +0.05 → +0.05 | +0.13 → +0.07 | +0.28 → +0.21 | +0.26 → +0.24 | +0.05 → +0.03 | +0.16 → +0.07 | +0.42 → +0.39 | +0.39 → +0.36 |

- **Medium shadows:** outside the city, the extra cost of High traffic with Medium shadows halved, and is now close to its cost with shadows Off.
- **In the city:** the cost hardly moved, because the changes save time at every density. Most of what remains is the drawing and simulation described under [What was not changed](#what-was-not-changed).

These figures come from the two-pass comparison and differ slightly from the one-pass baseline table [above](#what-high-traffic-costs). For example, x86-64 Medium `city-turn` is +1.11 ms here against +1.19 there. Compare figures only within one table.

### Other sizes

Frame rate, baseline → candidate, High traffic (marked \* where the two passes overlap):

| Size | Section | x86-64 Medium | x86-64 High | i686 Medium | i686 High |
| --- | --- | --- | --- | --- | --- |
| 640 × 480 | `city-turn` | 156.6 → 159.8 (+2.0%) | 145.5 → 147.0 (+1.0%) | 114.2 → 116.5 (+2.0%) | 105.8 → 107.6 (+1.7%) |
| 640 × 480 | `city-ahead` | 139.3 → 142.1 (+2.1%) | 131.8 → 133.5 (+1.3%) | 102.0 → 103.7 (+1.7%) | 96.0 → 97.4 (+1.5%) |
| 640 × 480 | `sky` | 614.2 → 654.6 (+6.6%) | 562.1 → 577.9 (+2.8%) | 462.5 → 494.6 (+6.9%) | 412.3 → 422.7 (+2.5%) |
| 640 × 480 | `ground` | 740.8 → 803.4 (+8.5%) | 672.7 → 683.4 (+1.6%) | 597.4 → 645.8 (+8.1%) | 507.7 → 512.7 (+1.0%) |
| 3840 × 2160 | `city-turn` | 137.6 → 139.8 (+1.6%) | 128.9 → 130.0 (+0.9%) | 104.5 → 106.8 (+2.2%) | 97.3 → 98.3 (+1.0%) |
| 3840 × 2160 | `city-ahead` | 107.7 → 109.6 (+1.7%) | 102.6 → 103.9 (+1.3%) | 80.4 → 82.0 (+2.0%) | 76.1 → 77.0 (+1.1%) |
| 3840 × 2160 | `sky` | 523.8 → 551.0 (+5.2%) | 484.6 → 495.4 (+2.2%) | 400.9 → 426.0 (+6.3%) | 364.2 → 372.1 (+2.2%) |
| 3840 × 2160 | `ground` | 224.1 → 223.3 (−0.4%)\* | 225.5 → 225.4 (−0.1%)\* | 224.1 → 223.9 (−0.1%)\* | 242.7 → 235.7 (−2.9%) |

The candidate was faster in 28 of these 32 configurations. The exceptions are the four 4K `ground` rows.

### The 4K ground view

**The view is limited by the graphics card.** At 3840 × 2160 the `ground` view runs at 223–226 FPS in six of the eight measurements, whatever the player, architecture or shadow tier. At 1080p the same view runs at 430–660 FPS. So the CPU time these changes save cannot show at 4K.

Three of the four 4K `ground` rows are equal within the spread of their passes.

**The fourth row.** It is the i686 player with High shadows: 242.7 → 235.7 FPS, with the passes 241.3 and 244.1 against 235.5 and 235.9.
- **Where the difference sits.** Split into quarters, the section's frame time is the same for both players in the last three quarters (5.45 → 5.50, 4.06 → 4.06 and 2.74 → 2.72 ms). The difference is all in the first quarter: 4.33 ms for the baseline against 4.71 ms for the candidate, from the first pass of each.
- **It is the baseline that stands out.** In that first quarter, the x86-64 flights of both players took 5.43–5.45 ms. So the i686 baseline was unusually fast at the start of the section, and the candidate is closer to every other flight.
- **The work was the same.** Draws, triangles, packets and shadow casters are identical frame by frame, across all the frames both flights drew. The same i686 configuration at 1080p is 2.4% faster with the candidate.

This is an observation, not an explanation. The likely cause is how the graphics card paces a GPU-bound section. That has not been tested: these flights recorded no frame parts and no GPU timing. A `--parts` pair of this one configuration would show whether the candidate's CPU work there is lower, as it is at every other size ([next work](#next-work)).

### Frame parts

One `--parts` flight per player at 1080p with High traffic located the saving. Change in milliseconds a frame, candidate minus baseline:

| Shadows | Section | x86-64 shadows | x86-64 engine | x86-64 frame | i686 shadows | i686 engine | i686 frame |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Medium | `city-turn` | −0.052 | −0.047 | −0.150 | −0.066 | −0.092 | −0.206 |
| Medium | `sky` | −0.059 | −0.049 | −0.116 | −0.063 | −0.058 | −0.149 |
| Medium | `ground` | −0.051 | −0.038 | −0.095 | −0.072 | −0.046 | −0.120 |
| High | `city-turn` | −0.033 | −0.019 | −0.055 | −0.028 | −0.109 | −0.224 |
| High | `sky` | −0.031 | −0.013 | −0.042 | −0.020 | −0.023 | −0.047 |
| soft | `city-turn` | −0.025 | −0.062 | −0.132 | −0.014 | +0.001 | −0.052 |

- **`shadows`, the vehicle-shadow pass:** shorter in every configuration of both architectures, by 0.05–0.07 ms with Medium shadows and 0.01–0.04 ms with High and soft.
- **`engine`:** most of the rest is here. `engine` is the remainder of the frame that the port does not time separately ([frame parts (reference)](HISTORICAL-REFERENCES.md#ref-7fc54c97a68b)); it includes the per-model cockpit test and the shadow lookups made while the original game draws.
- **`bridge` and `draw`:** they change by less than 0.1 ms.
- **Single flights:** one flight per player gives each value. Read differences under about 0.03 ms as noise.

### Profiles

Private 2 ms stack samples of x86-64 1080p flights with High traffic, profile1 (baseline) against profile2 (candidate), over `city-turn` and `city-ahead`:
- **Sampled CPU:** it fell by 0.22 ms a frame with Medium shadows and 0.10 ms with High.
- **The functions these changes target:** each fell to almost nothing. With Medium shadows:
  - `gp_vehicle_shadows_seen` went from 0.027 to 0.001 ms;
  - `gp_native_shadow_caster_needs_animation` from 0.012 to 0.001;
  - `gp_vehicle_shadows_receiver_owner` from 0.011 to 0.001;
  - `getenv` from 0.020 to 0.009.
- **Pose cache:** with High shadows, `gp_native_shadow_surfaces_add_pair` fell from 0.576 to 0.540 ms as the pose cache stopped being emptied every frame.
- **Driver:** time in the graphics driver changed by no more than +0.04 ms.

## How the optimisation rule is met

| Change | Same pictures | Every system | General gain |
| --- | --- | --- | --- |
| Registry index | Finds the same entry as the linear search (unit test); identical pictures | Shared code on both architectures and every renderer; without memory for the table it falls back to the same linear search | Removes a search of up to 254 entries per animated vehicle per frame |
| Medium-tier early rejection | Rejects only what the later test rejects (unit test, 42 cases); identical pictures | Every system using the Medium tier | Skips source reads, transform refreshes and footprints for civilian traffic: Medium's traffic cost outside the city halved |
| Caster index and pose cache | Same entries and footprints; the unit test compares every field with the scans; identical pictures | Every system with enhanced shadows; falls back to the scans without memory | Removes 256-entry scans per vehicle and the per-frame refilling of the footprint cache |
| Cockpit test order | Same tests in a different order, both read-only; identical pictures | Every system | Removes one `getenv` per drawn model |

- **Pictures.** "Identical pictures" means the [picture check](#the-picture-check): 30 of 30 comparable pairs were byte-identical. The pairs compare the baseline, the candidate, and the candidate with `GP_CASTER_INDEX=0`, so they cover the four changes together and the switched ones separately. None needed the rule's one-step allowance.
- **Every system.** No change has a system-specific path, and no setting is greyed out.
- **General gain.** The gain was measured on both architectures, at 640 × 480, 1920 × 1080 and 3840 × 2160, with every shadow mode and density ([measurements](#measurements-after-the-changes)):
  - The candidate was faster wherever the CPU limits the frame.
  - At 4K, where the graphics card limits the `ground` view, three results were equal and one was 2.9% slower ([the 4K ground view](#the-4k-ground-view)).
  - The ThinkPad T43 was not measured; [T43 testing is deferred (reference)](HISTORICAL-REFERENCES.md#ref-14313e6c9452).

## What was not changed

Most of the city cost of High traffic is drawing about 480 more models a frame through the bridge's per-face path and the driver, and the original game's own simulation of the traffic. These are shared with every model in the city, not specific to traffic, and making them cheaper exactly is the work of [Rewrite 2](FRAMERATE-REWRITES.md#next-work). The original simulation is lifted code and is not changed. The 1,588-entry linear search in `gp_vehicle_source_find` looked like a candidate but cost about 0.01 ms a frame, so it was left alone.

## How to repeat it

From `gp1`, with no other GPU or build work running:

```bash
python3 scripts/bench_traffic.py sweep .local/NEW --player "base=PATH/{bits}/gpolice-native"
```

`{bits}` expands to `build` or `build32`, and the player's directory needs the game's `assets` beside it (a symbolic link is enough). The defaults fly both architectures, 640 × 480, 1920 × 1080 and 3840 × 2160, shadow modes off, medium, high and soft, and all three densities with the fixed clock and pinning: 72 flights an architecture. Add a second `--player` to compare two players; `--repeats 2` adds a reversed pass, `--parts` the frame parts, `--player-env LABEL:GP_CASTER_INDEX=0` a switch on one side only, and `--ini SECTION.KEY=VALUE` another setting. `python3 scripts/bench_traffic.py summary .local/NEW` rewrites `summary.md` and `summary.json`. [Testing](TESTING.md#traffic-density-flights--9-december-2026)

**The comparison in this report** used these commands, with `OLD` and `NEW` the directories holding each player's `build` and `build32`:

```bash
P=(--player "baseline=OLD/{bits}/gpolice-native" --player "candidate=NEW/{bits}/gpolice-native")
python3 scripts/bench_traffic.py sweep .local/NAME/compare1080 "${P[@]}" --sizes 1920x1080 --repeats 2
python3 scripts/bench_traffic.py sweep .local/NAME/compare-sizes "${P[@]}" --sizes 640x480 3840x2160 --modes medium high --densities high --repeats 2
python3 scripts/bench_traffic.py sweep .local/NAME/compare-parts "${P[@]}" --sizes 1920x1080 --modes medium high soft --densities high --parts
```

**Picture flights** use `bench_shadows.py run` directly:
- **Command:** add `--route bench/traffic-mission1.txt --step-ms 7 --cpus 3-5,9-11 --ini Graphics.TrafficDensity=high`, plus `--env GP_BLOOM_CAPTURE_DIR=ABSOLUTE_DIR --env GP_BLOOM_CAPTURE_FRAME=1800` or `4000`.
- **Switched side:** add `--env GP_CASTER_INDEX=0`.
- **Start count:** before comparing images, count the `game` frames in each flight's `frames.csv` before the first `city-turn` row. Compare only flights with the same count.

The images are disc-derived and stay under `.local`.

## Next work

1. Measure on the ThinkPad T43 when new T43 kits resume ([T43 follow-up (reference)](HISTORICAL-REFERENCES.md#ref-14313e6c9452)). The workstation's numbers cannot be read across: the laptop pays about 19.5 µs a face.
2. The city's traffic cost is per drawn model: [Rewrite 2](FRAMERATE-REWRITES.md#next-work) is where it can fall further. *(Later on 9 December 2026: Rewrite 2 was [closed](FRAMERATE-REWRITES.md#rewrite-2--closed); its step 4, the per-face processing `489434`, continues as separate work.)*
3. In the baseline sweep, the 4K `ground` frame rate rose slightly with more traffic. This is unexplained, and it does not affect these changes.
4. Fly a `--parts` pair of the i686 player at 3840 × 2160 with High shadows and High traffic. It would show whether the 2.9% lower `ground` frame rate there ([the 4K ground view](#the-4k-ground-view)) comes with lower CPU work, as everywhere else, or not.
5. Mission 1's start takes 1,644 or 1,645 frames at random, which spoils some picture pairs. Making the capture count from the start of `city-turn` instead of from launch would make every pair comparable.
