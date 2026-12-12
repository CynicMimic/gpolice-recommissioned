# Frame-rate rewrites · started 9 December 2026

This guide covers the work started on 9 December 2026 from the three rewrites in the [frame-rate gap assessment](FRAMERATE-GAP-ASSESSMENT-20261209.md#what-would-have-to-be-rewritten). The user asked for all three to start, and for **no frame-rate testing until they give permission**. Nothing here has been timed. Every check below is a correctness or picture check.

*(Later on 9 December 2026 the user approved frame-rate checks. The [measurements](#measurements) were made after the picture checks.)*

*(Later still on 9 December 2026 the user closed Rewrite 2 and moved its step 4, a native `489434`, to separate work. [What Rewrite 2 delivered](#rewrite-2--closed). The same evening the inline owner copy went into the game [for i686 only](#rewrite-1--inline-owner-copy-on-i686).)*

## Contents

- [Where each rewrite stands](#where-each-rewrite-stands)
- [Rewrite 1 · Owner reads of guest memory](#rewrite-1--owner-reads-of-guest-memory)
- [Rewrite 1 · Texture identity memo](#rewrite-1--texture-identity-memo)
- [Rewrite 1 · Unused colour scan removed](#rewrite-1--unused-colour-scan-removed)
- [Rewrite 1 · In-order draw merging was already present](#rewrite-1--in-order-draw-merging-was-already-present)
- [Rewrite 1 · Inline owner copy on i686](#rewrite-1--inline-owner-copy-on-i686)
- [Rewrite 2 · Model-path oracle](#rewrite-2--model-path-oracle)
- [Rewrite 2 · Native model transform](#rewrite-2--native-model-transform)
- [Rewrite 2 · Native corner projection (measured, not kept)](#rewrite-2--native-corner-projection-measured-not-kept)
- [Rewrite 2 · Closed](#rewrite-2--closed)
- [Rewrite 2 · Native face processing (measured, not kept)](#rewrite-2--native-face-processing-measured-not-kept)
- [Rewrite 3 · World-geometry survey](#rewrite-3--world-geometry-survey)
- [Switches](#switches)
- [The picture check](#the-picture-check)
- [Measurements](#measurements)
- [How the optimisation rule is met](#how-the-optimisation-rule-is-met)
- [How it was checked](#how-it-was-checked)
- [Next work](#next-work)

## Where each rewrite stands

| Rewrite | Piece | State on 9 December 2026 | Default |
| --- | --- | --- | --- |
| 1 | Owner reads of guest memory (the assessment's "per-model validated reads") | Done | On, exact |
| 1 | Texture identity memo (the assessment's "material resolution cache") | Done for the indexed textured-face path | On, exact |
| 1 | Unused per-face vertex-colour scan | Removed | Exact |
| 1 | In-order draw merging on OpenGL 1.4–2.1 | Already present since the adjacent batch; no change needed. The assessment was wrong to list it as new work | On |
| 1, 2 | Oracle and live comparison harness (stage 4 step 1) | Done for the transform routine `4875B8`, as a lifted self-replay. *(Later on 9 December 2026: it now compares the lifted routine with the native transform; `GP_NATIVE_TRANSFORM=0` gives the self-replay.)* | Off |
| 2 | Native model transform `4875B8`, formats 0–3 (stage 4 step 3, first part) | Done, exact. *(Added later on 9 December 2026.)* [Section](#rewrite-2--native-model-transform) | On, exact |
| 1 | Inline copy in owner reads | Measured later on 9 December 2026 and not kept: faster on i686, slower in the x86-64 city ([section](#inline-owner-copy)). *(Later still on 9 December 2026, by the user's decision: in the game on i686 only, where every section gained 4.6–6.4 %; the 64-bit host keeps `memcpy` ([section](#rewrite-1--inline-owner-copy-on-i686)).)* | — *(later: on i686, exact; no switch)* |
| 2 | Native projection (`489158`) and divisions (`487988`), the rest of stage 4 step 3 | Not started. *(Later on 9 December 2026: the projection was written and is exact, but it is slower than the lifted loop, so it was not kept ([section](#rewrite-2--native-corner-projection-measured-not-kept)). The divisions in `487988` were not started.)* *(Closed with Rewrite 2 later on 9 December 2026; the divisions were never started.)* | — |
| 2 | Native face processing `489434` (stage 4 step 4) | Not started when Rewrite 2 was [closed](#rewrite-2--closed) later on 9 December 2026. The user moved it to separate work, begun the same evening *(10 December 2026: written and exact on random input, but the derived city saving was 0.15–0.23 ms, under the step's 0.3 ms bar, so it was not kept and not flown; [section](#rewrite-2--native-face-processing-measured-not-kept).)* *(11–12 December 2026: taken into the game by Rewrite 3's completion, with a direct hand-off to the bridge that removes the decoder's checked reads, which the 10 December figure left in; it is on by default and saves 12 % of a busy Max city frame on top of stage A1 ([stage A2](GPU-RESIDENT-GEOMETRY.md#stage-a2)).)* | — |
| 3 | Survey of the geometry a GPU-resident world must hold | Done, read only | Off |
| 3 | GPU-resident drawing | Not started. It changes edge pixels, so it needs the user's decision before it can be offered even as an option *(11 December 2026: the user asked for it to begin, on `performance-rewrite`. The [GPU-resident geometry plan](GPU-RESIDENT-GEOMETRY.md) splits it in two. Phase A keeps every position exact, so its pictures are identical by construction. Phase B moves positions to the GPU and needs a pixel comparison.)* *(Later on 11 December 2026: stage A0 passed its gate, and A1's computation and draw oracle match the current path exactly; [progress](GPU-RESIDENT-GEOMETRY.md#stage-a1-progress-11-december-2026).)* *(Later still: behind `GP_RESIDENT_WORLD`, off by default, city cells are drawn without the lifted loop, with byte-identical pictures; [resident path](GPU-RESIDENT-GEOMETRY.md#stage-a1-resident-path-11-december-2026).)* *(Later again: the guest stack and dumps match too, and the switch was checked on Extreme, i686 and the full route; [results](GPU-RESIDENT-GEOMETRY.md#the-switch-on-extreme-and-the-full-route).)* *(Later still: resident faces reuse the last face's material events when their inputs are equal; [material memo](GPU-RESIDENT-GEOMETRY.md#the-material-memo).)* | — |

## Rewrite 1 · Owner reads of guest memory

**What changed.** Every read the native engine makes of the original game's memory (the bridge, the face decoders, the material mirror and the vehicle-shadow casters) goes through `hle_vm_read`. A read outside the pinned main image and heap carve chunks took the reservation lock and searched the range table. In a city frame these checked reads cost about 1.1 ms on x86-64, a third of it in the lock (city-only profile, [assessment](FRAMERATE-GAP-ASSESSMENT-20261209.md#where-a-gp1-city-frame-goes)). The vertex records at `[53E020]` and the face lists are in such ranges, and every face reads them several times.

`hle_vm_read_owned` now serves these reads. It accepts and rejects exactly what `hle_vm_read` does and copies the same bytes. The difference is that the thread holding the machine keeps the last four ranges it validated, each tagged with a release generation. A read wholly inside one of them, while the generation is unchanged, copies without the lock. A miss takes the lock once, validates the range as before and keeps it. Pinned ranges (the main image and heap carve chunks) never expire.

**Why it is exact.** A range can only stop being readable when it is released. Every release bumps the generation, under the range lock, before the range leaves the table (`vm_release_locked` on x86-64; `flat_free` and `flat_resize` on i686). Every release runs with the machine held: they come from guest imports (`VirtualFree`, `HeapFree`, `UnmapViewOfFile` and their relatives) or from host shims those imports call. No host thread frees guest memory (the audio feeder, multimedia timers and the software rasteriser workers do not, and their guest callbacks take the machine). The owner path is used only when the calling thread holds the machine (`hle_machine_held`: the thread is inside lifted code or a call from it). A thread gives the machine up only between `hle_block_begin` and `hle_block_end`, around a sleep or a wait, and the runtime already forbids touching guest-shared state there, so no engine read runs in that window. So no release can fall between the generation check and the copy. Other threads take the old path. Reservations are disjoint, so a range kept since the last release is still the only one that can contain the address.

**Data flow.** `oem_runtime.c` `read_memory` (the engine view's reader) → `hle_vm_read_owned` → kept range or locked validation. The material mirror's pre-write check and `native_shadow_live.c` `read_bytes` use the same call.

**Source.** `third_party/pcrecomp/runtime/win32hle/guest_mem.c` (generation, kept ranges, both architectures), `host_lite.c` (`hle_machine_held`, a new function; the yield and block code is unchanged), `win32hle.h`, `src/render/oem_runtime.c`, `src/render/shadows/native_shadow_live.c`. The three runtime files are framework changes, recorded in [pcrecomp-owner-reads.patch](../patches/pcrecomp-owner-reads.patch) and applied after the scheduling patch by `scripts/verify_patches.py` ([build reproducibility](BUILD-REPRODUCIBILITY.md)). `GP_OWNED_READS=0` sends every engine read through `hle_vm_read` again.

**Validation and recovery.** `GP_READ_ORACLE=1` repeats every engine read through `hle_vm_read` and stops the game with `[read-oracle] MISMATCH` on any difference in the result or the bytes. The unit test `guest-mem-pinned-reads` compares the owner path with the reference table scan for random reads while ranges are reserved, released and reallocated, with and without the machine.

**Limits.** The i686 host keeps fewer ranges valid for long. There every heap block is its own tracked range and every `HeapFree` bumps the generation, so kept ranges are revalidated more often than on x86-64. That costs a locked lookup, never correctness. If a future host thread ever frees guest memory without the machine, this argument no longer holds; the comment in `guest_mem.c` states the requirement.

## Rewrite 1 · Texture identity memo

**What changed.** For each indexed textured face (`499138`, `499608`, `49B5E4`, `49B5F4`), the bridge looked up the face's GPU texture (`texture_for_draw`) and its registration slot link (`gp_native_session_texture_link`), then checked the link against the face's device binding. The bridge now keeps 256 memo entries keyed by the owning handle, the registration index and the device binding. An entry is used only while the **resource generation** is unchanged.

**Why it is exact.** The result of those lookups depends only on the key, the texture cache, the registration owner and whether the native session is attached. Every function that can change any of them bumps `gp_engine_resource_generation` first: `gp_engine_textures_create`, `_destroy`, `gp_engine_texture_stage`, `_ensure`, `_register`, `_remove`, `gp_engine_textures_suspend`, `_prepare`, `_refresh`, `gp_engine_registration_owner_create`, `_destroy`, `_register`, `_reset`, and session attach and detach. The counter is process-wide, so a texture cache freed and reallocated at the same address cannot reuse an entry. The generation is read after the full lookup, because a first upload during that lookup bumps it.

**Source.** `src/render/engine_bridge.c` (`indexed_identity`), `src/render/engine_texture.c` and `.h`, `src/render/engine_registration_owner.c`, `src/render/native_session.c`.

**Validation.** `GP_MATERIAL_ORACLE=1` repeats the full lookup for every memo hit and stops with `[material-oracle] MISMATCH` on any difference in the texture or the link. `GP_TEXTURE_MEMO=0` turns the memo off.

**Limits.** Linked faces (`textured_face_now`), sprites and UI quads still use the full lookup. They are far fewer in a city frame.

## Rewrite 1 · Unused colour scan removed

`engine_live_material.c` compared every vertex colour with the first before resolving a face's material, and passed the result to `gp_engine_material_resolve`, which ignores it (the native flat varying uses the first vertex). The scan is gone and the argument is a constant. Exact by inspection: the function's result does not depend on the argument.

The assessment's "material resolution cache" was meant to cover this and the identity lookups. `gp_engine_material_resolve` itself is about 20 comparisons; a cache keyed on the whole material state would cost as much as it saves, so it was not added.

## Rewrite 1 · In-order draw merging was already present

The assessment listed in-order draw merging on the OpenGL 1.4–2.1 renderer as new work. It is not. `draw_packet` in `native_render.c` already queues gameplay packets in adjacent runs when primitive, texture, complete material, fog colour and visibility match, without reordering. `batch.enabled` is set before the legacy context opens, and `flush_batch` reaches `legacy_draw` through `submit_gpu`, so the legacy renderer receives one call per run ([renderer guide](NATIVE-RENDERER.md)). `GP_RENDER_BATCH=0` turns it off for comparisons. What remains on the legacy path is the per-run state set-up, already filtered, and the per-vertex conversion in `legacy_draw`, whose divisions cannot become multiplications without changing rounding.

<a id="i686-owner-copy"></a>

## Rewrite 1 · Inline owner copy on i686

*Added later on 9 December 2026, by the user's decision.* On 32-bit hosts, a cached owner read now copies its bytes inline instead of calling the C library's `memcpy`. The 64-bit host is unchanged. On the workstation this made the i686 player 4.6–6.4 % faster in every section of the benchmark route. Each read still delivers exactly the same bytes, so the game's state and pictures do not change. There is no setting.

**The problem it addresses.** [Owner reads](#rewrite-1--owner-reads-of-guest-memory) are how the native engine reads the original game's memory: the bridge's draw lists, the face decoders, the material mirror and the vehicle-shadow pass. A city frame makes about 120,000 of them (47 a draw, [counted](#city-profile-after-the-transform)). Almost all of them find their range in the reading thread's cache of kept ranges, so a read costs only the cache check and the copy. The copy was a `memcpy` call with a size known only at run time. Owner reads are small. By count, 11 % are of 1 or 2 bytes, 56 % of 3 or 4 bytes, 8 % of 5 to 8 bytes, 21 % of 9 to 32 bytes and 4 % larger (from the counting player). For so few bytes the library call is a noticeable part of the read on x86-64 and a large part on i686. Timed on its own, an i686 read took 8.8–9.3 ns with `memcpy` and 6.4–6.5 ns with the inline copy on one textured face's 20 reads, and 18.6–20.5 against 13.7 ns with sizes drawn from the counted mix ([benchmark](#why-i686-gained-and-x86-64-lost)).

**What changed.** `owned_copy`, a new function in `third_party/pcrecomp/runtime/win32hle/guest_mem.c`, copies 1 to 32 bytes in at most four loads and four stores, chosen by size:

| Size in bytes | Loads and stores |
| --- | --- |
| 1 | one byte |
| 2–3 | two 16-bit words: the first 2 bytes and the last 2 |
| 4–7 | two 32-bit words: the first 4 bytes and the last 4 |
| 8–15 | two 64-bit words: the first 8 bytes and the last 8 |
| 16–32 | four 64-bit words: bytes 0–7, bytes 8–15, the 8 bytes that start 16 before the end, and the last 8 |
| 0, or more than 32 | `memcpy`, as before |

When a size is not a power of two, the second load overlaps the first, so the overlapping bytes are copied twice with the same values. Every load is made before any store. Each load and store goes through `memcpy` with a constant size into a local variable, which the compiler turns into a single unaligned move; x86 processors allow unaligned access, so no alignment is required.

The flat (32-bit) `hle_vm_read_owned` uses `owned_copy` in both places where it copies a cached read: a read inside a kept range whose generation is unchanged, and a read inside the pinned main image, which is then kept. Reads that miss still take the range lock, validate the range and copy with `memcpy`, as before. `owned_copy` and its uses are compiled only when `HLE_FLAT` is defined. `win32hle.h` defines it for every 32-bit host, because there guest addresses are host addresses (`g_mem_base` is 0). The 64-bit `hle_vm_read_owned` still ends a cached read with `memcpy`.

**Data flow.** As for owner reads, except at the end: `oem_runtime.c` `read_memory` (the engine view's reader) → `hle_vm_read_owned` → if the machine is not held, `hle_vm_read` → kept range or pinned image: `owned_copy` on i686, `memcpy` on x86-64 → otherwise locked validation and `memcpy`. The material mirror's pre-write check and `native_shadow_live.c` `read_bytes` reach the same function.

**Why it is exact.** The two (or four) loads of a size class together cover exactly the bytes from `in` to `in + size`, and the stores cover exactly the bytes from `out` to `out + size`. No byte outside either range is read or written. The cache check before the copy is unchanged, so the copy runs only where `memcpy` ran before.

**Why i686 only.** The first candidate used the copy on both architectures. In an ABBA matrix (below) it made i686 4.6–6.4 % faster in every section, but the x86-64 city 1.4–2.2 % slower. Timed alone, the x86-64 read path was faster with the copy, by 0.7–0.8 ns a read. In play, though, the copy's x86-64 effect could not be separated from where the rest of the runtime's code landed: on this processor, code placement alone moves an x86-64 frame rate by a few per cent ([investigation](#why-i686-gained-and-x86-64-lost), and its dated correction). On i686 the gain is at least as large as the largest difference between two placements seen on x86-64 (4.5 %). It appears in every section, with every copy flight faster than every baseline flight, and it matches what the isolated timing predicts: 0.3–0.8 ms a city frame against 0.51 ms measured (derived). On 9 December 2026 the user decided to keep the copy on i686 only and to stop testing the x86-64 question.

**How the optimisation rule is met.**

* *Same pictures.* Every read delivers the same bytes as before, so the game's state and everything drawn from it are the same. The copy test below checks this for every size and alignment. No picture capture was made for this change. The i686 player cannot run `verify_attract.py`, and the user stopped testing before a route capture was taken. Three of the four i686 candidate flights drew the same work as the baselines in every frame from `load` on; the fourth is discussed under limits.
* *Every system.* Every 32-bit system runs the same code; there is no reduced path for any machine. The 64-bit build keeps `memcpy`. That is a per-architecture choice, made by the user, between two paths that deliver identical bytes, not a lower-quality path.
* *General gain.* The cost it removes is the 32-bit build's library call for a few bytes, not a feature of one processor, so it is expected wherever the i686 build runs. It was measured only on the workstation; the T43 (an i686 Pentium M) has not been measured, as T43 testing is deferred.

**Measurements.** ABBA matrix on the workstation (`bench_shadows.py matrix`, 1920 × 1080, NVIDIA GPU, `--step-ms 7`, `--cpus 3-5,9-11`, private city route, hard shadows), two blocks and eight flights an architecture. Baseline: copies of the committed players (`f238bbb0…`, `62741248…`). Candidate: the copy on both architectures (`395c36a4…`, `f105dc47…`). The i686 player now built from this source is byte-identical to that candidate, `f105dc47…`, so these i686 figures are for exactly the player in the game.

| i686 section, FPS | Committed → inline copy | Flights, committed | Flights, inline copy |
| --- | --- | --- | --- |
| `load` | 314.9 → 329.3 (+4.6 %) | 315, 315, 314, 316 | 334, 331, 322, 331 |
| `sky` | 373.8 → 394.2 (+5.5 %) | 371, 375, 374, 375 | 389, 397, 395, 396 |
| `dive` | 297.7 → 316.6 (+6.4 %) | 297, 298, 299, 297 | 322, 317, 314, 314 |
| `climb` | 237.8 → 251.6 (+5.8 %) | 237, 240, 236, 238 | 250, 252, 253, 251 |
| `intro` | 94.4 → 99.7 (+5.6 %) | 94, 95, 94, 94 | 100, 100, 99, 99 |
| `city-turn` | 98.6 → 103.8 (+5.4 %) | 98, 99, 98, 99 | 104, 104, 103, 104 |
| `city-ahead` | 77.0 → 80.6 (+4.6 %) | 77, 77, 77, 77 | 78, 82, 81, 81 |
| `ground` | 436.9 → 459.0 (+5.1 %) | 435, 440, 438, 435 | 456, 462, 457, 461 |

In the city a frame took about 0.5 ms less (10.14 → 9.63 ms at `city-turn`). Every candidate flight was faster than every baseline flight in every section listed.

**Validation.**

* *Copy test.* `tests/guest_mem_pinned_reads.c` (`copy_check`) copies every size from 0 to 64 bytes, from each of 16 source alignments to each of 16 destination alignments, through `owned_copy`. It fills the source with random bytes and the destination with the guard value `A5h`. It then requires the destination to hold exactly the source bytes and every byte outside it to still hold the guard. Since this change it is compiled only on 32-bit hosts, where `owned_copy` exists. On 9 December 2026 it passed on both hosts against the candidate, whose 32-bit `guest_mem.c` code is the same as the final change, together with the test's existing random comparison of owner reads with the reference path. After the change was narrowed to i686, both test programs were rebuilt but not run again, at the user's request. The i686 player's byte identity with the tested candidate stands in for that run.
* *Players.* The x86-64 player built from this source is byte-identical to the one built before the change (`f238bbb0…`), so x86-64 behaves exactly as before. The i686 player is byte-identical to the flown candidate (`f105dc47…`).
* *Patch stack.* `scripts/verify_patches.py` applies every patch to the pinned upstream files and finds the result identical to the working runtime (17 files).

**Limits.**

* One i686 candidate flight (`32-hard-r1-2-candidate`) drew different traffic from frame 585 of `load` to the end, so its game state had drifted. A copy that delivers the same bytes cannot change the game's logic by itself. A faster frame can, if some game state depends on real time, as the attract demo's clock order does ([picture check](#the-picture-check)). That explanation is **untested**. The drifted flight's frame rates were within the other candidate flights' range.
* Whether code placement adds to or takes from the i686 gain was not tested. The gain is the same size in every section and matches the isolated timing, so placement is unlikely to explain it (derived, not measured).
* The copy has no off switch. `GP_OWNED_READS=0` bypasses owner reads entirely, the copy included, which compares against the path before Rewrite 1, not against `memcpy`.
* The x86-64 question is unresolved: the copy is faster there on its own, but its effect in play was not separated from placement.

**Source.** [pcrecomp-owner-reads.patch](../patches/pcrecomp-owner-reads.patch) is the record of the runtime change. `scripts/verify_patches.py` and `scripts/bootstrap.sh` (through `--apply`) apply it last, after the scheduling patch. It changes `guest_mem.c` (`owned_copy` and the flat `hle_vm_read_owned`); `HLE_FLAT` is defined in `win32hle.h`. The test is `tests/guest_mem_pinned_reads.c`, built as the `guest-mem-pinned-reads-test` target in both build trees.

**Updating a checkout.** A checkout whose runtime already carries the previous version of the owner-read patch is refused by `verify_patches.py --apply`, because its `guest_mem.c` matches no stage of the new patch stack. Restore that one file from the pinned upstream commit, then apply the stack again, from `gp1` (the same procedure as in the [development checkpoint (reference)](HISTORICAL-REFERENCES.md#ref-3e9464396ca4)). Rebuild both players afterwards:

```bash
git -C third_party/pcrecomp checkout "$(cat evidence/pcrecomp-commit.txt)" -- runtime/win32hle/guest_mem.c && python3 -B scripts/verify_patches.py --apply && python3 -B scripts/verify_patches.py
```

## Rewrite 2 · Model-path oracle

**What it does.** Stage 4 step 1 of the [native model path](NATIVE-MODEL-PATH-ASSESSMENT-20261209.md#recommendation): a live per-call comparison for a lifted routine. For a sampled call the oracle

1. saves the register file (general registers, lazy flags, x87 stack and control word) and copies every tracked guest range;
2. runs the lifted routine (run A) and records every byte that changed, as runs of addresses;
3. puts those bytes and the registers back;
4. runs the candidate from the same state (run B);
5. requires run B to change exactly the same bytes to the same values and leave the same registers.

Until a native candidate is registered with `gp_model_oracle_candidate`, run B is the lifted routine again. *(Superseded later on 9 December 2026: `gp_model_oracle_candidate` is gone. Run B is now the [native model transform](#rewrite-2--native-model-transform), or the lifted routine again with `GP_NATIVE_TRANSFORM=0`; the report says which.)* That self-replay is the stage 4 gate: no later comparison can be trusted until the lifted path agrees with itself. Both runs hold the machine, and the oracle clears the lifted loops' yield hook (`recomp_yield_hook`) for both and puts it back afterwards, so no other guest thread runs between them. `4875B8` calls no import, so the other yield point (`shim_entry`) is never reached. The runtime's own yield code is unchanged (see [the picture check](#the-picture-check)).

**Where it is hooked.** `scripts/integrate_model_oracle.py` adds one branch at the entry of `sub_004875B8`, the model transform. It is idempotent and is the last step of `scripts/lift.sh`. Unset, the branch returns 0 and the routine runs as before.

**Eligible routines.** Only `4875B8`, which calls no other routine and no native hook. Routines that draw (`489434` and the linked-face family) need run A's draws suppressed first; that is part of stage 4 step 4.

**Source.** `src/model_oracle.c`, `scripts/integrate_model_oracle.py`, `evidence/model-oracle-integration.json`, and `hle_vm_ranges` in the runtime.

## Rewrite 2 · Native model transform

*Added later on 9 December 2026.* This is the first part of stage 4 step 3 of the [native model path](NATIVE-MODEL-PATH-ASSESSMENT-20261209.md#recommendation): the model transform `4875B8` written by hand in C and checked against the lifted routine until it matches byte for byte. It is on by default on every system and architecture. There is no player setting; `GP_NATIVE_TRANSFORM=0` runs the lifted routine for comparisons.

**What the routine does.** Before a shape is drawn, `4875B8` turns its vertices into camera space. It receives the shape record in `eax`, the object's rotation in `edx` (a basis of nine signed 16-bit numbers, b0–b8, scaled by 2¹⁴) and, at `[53E020]`, the array of 32-byte vertex records it fills. The low two bits of the shape's word at +2 select the vertex format, and `[shape+22h]` points to the vertex data.

* *Format 1* stores three 16-bit coordinates a vertex. Camera X is x·b0 + y·b3 + z·b6, Y is x·b1 + y·b4 + z·b7 and Z is x·b2 + y·b5 + z·b8.
* *Format 2* stores the shape compactly. Three counts n0–n2 come first, then n0 x values, n1 y values and n2 z values. The routine multiplies each value by its row of the basis into a table of 12-byte entries at `[53E02C]`, three 32-bit products each. Each vertex is then three index words, one per axis; it adds the indexed entries, or subtracts one when its word has bit 15 set. Shapes reuse the same few coordinates, so this saves multiplications.
* *Formats 0 and 3* transform nothing.

Each record receives X, Y and Z at +18h, +1Ah and +1Ch: the 32-bit sum shifted right by 14 bits, keeping the sign, cut to 16 bits. It also gets 80h at +1Eh ("not projected yet") and 0 at +1Fh. `[53E052]` holds the vertex count. The [world-geometry survey](#rewrite-3--world-geometry-survey) found almost every call is format 2: about 81 calls a game pass in the attract demos and 99 in the city (at most 865).

**How a call reaches it.** The entry branch that [`integrate_model_oracle.py`](../scripts/integrate_model_oracle.py) adds to the lifted `sub_004875B8` calls `gp_model_oracle_enter` in `src/model_oracle.c`. With the oracle off, or on a call it does not sample, that hook calls `gp_native_transform_4875b8` in `src/native_transform.c`. If the native routine handles the call, the hook returns 1. The lifted body is then skipped, and the registers the native routine set are handed back to the caller. If it returns 0, the lifted body runs as before. The lift and its integration are unchanged, so `scripts/lift.sh` needs nothing new.

**What it must reproduce.** The oracle compares every byte of guest memory and every register, so the native routine reproduces everything the lifted routine leaves behind, not just the vertices:

* the vertex records, the product table and the vertex count;
* the five registers the routine pushes (`ebx`, `ecx`, `esi`, `edi`, `ebp`) and the ten or twelve local variables it leaves in its stack frame, below the caller's stack pointer;
* `eax`, `edx` and `esp` after its return. `eax` points past the data it read; `edx` is the vertex count for format 2.
* the lazy flags of its last comparison (the lifted code keeps the operands of the last flag-setting instruction rather than the flags themselves);
* the runtime's loop counter `g_backedges`, by the number of loop repetitions the lifted routine would have made.

The stack leftovers are dead in the original game as far as anyone knows. Writing them costs a dozen stores a call, and proving no later code reads them would need an audit of every caller. The arithmetic is the original's: 16-bit by 16-bit products summed modulo 2³², and arithmetic shifts. The order of operations does not matter, because integer addition wraps the same way in any order.

**When it leaves a call to the lifted routine.** The native routine returns 0, and the lifted routine runs unchanged, in three cases:

1. *A thread hand-over falls due during the call.* The lifted loops count back-edges and, every 65,536, hand the machine to the game's other threads. When the counter would reach that point inside this call, the lifted routine runs, so the hand-over happens at exactly the original instruction. In the city flights this was 673 and 701 calls out of 776,000 (0.09 %).
2. *The regions it writes touch the regions it reads.* The lifted routine re-reads its inputs from guest memory as it goes, so a write that landed on an input would change later reads. The native routine checks that its stack frame, the product table and the vertex records do not overlap:
   - the shape record, the data and index words, the basis and the count word;
   - the entries of the table it will read. It bounds these from the counts and counts them exactly only when that bound overlaps.

   This never happened in play (0 of 1.55 million calls in the oracle flights). Random input reaches it, and there the lifted routine gives the exact answer.
3. *A span would pass the 4 GiB guest address limit.* This applies only to the 64-bit host and never happens in play.

Each kind of refusal is reported once in the game log (`[native-transform] 4875B8 call left to the lifted routine: …`).

**Speed of the routine.** `tests/native_transform_harness.c time` calls each version 200,000 times on the same input in five alternating rounds and keeps each version's fastest round. It uses the release compiler flags, on the Ryzen 5 3600:

| Input | x86-64 lifted → native, ns a call | i686 lifted → native, ns a call |
| --- | --- | --- |
| Format 2, 80 vertices, 12 entries an axis | 890 → 410 (2.17 ×) | 857 → 561 (1.53 ×) |
| Format 2, 257 vertices | 2,665 → 1,208 (2.21 ×) | 2,543 → 1,593 (1.60 ×) |
| Format 1, 48 vertices | 374 → 163 (2.30 ×) | 321 → 170 (1.89 ×) |
| Format 1, 200 vertices | 1,520 → 617 (2.46 ×) | 1,292 → 628 (2.06 ×) |

The native routine keeps pointers in registers, uses one 8-byte store a record and computes the add-or-subtract without branches. The lifted code goes through the runtime's memory macros and its emulated flags at each step. The first native version, which read the guest memory base from a global variable at every access and branched on the sign bit, was only 1.2 × faster on x86-64 and slower than lifted code on i686 (0.78 ×). It was rewritten before any of the checks below. The routine is a small part of a frame: at 81–99 calls a pass, it saves roughly 0.05–0.1 ms of a city frame, part of the assessment's 0.1–0.3 ms for all of step 3. Flights did not resolve it: the city frame rate stayed within ±1 % ([measured](#rewrite-2-measured)).

**How exactness was checked.**

* *The oracle in play.* With `GP_MODEL_ORACLE=4875b8:97`, one call in 97 runs both versions from the same state and compares every byte and register. Results:
  - attract demo 1 on x86-64: 4,000 calls compared, and 8,000 more with every call sampled (`4875b8:1`);
  - the city route on each architecture: 8,000 calls compared.

  There were no differences. Every compared call in play was format 2.
* *Random input.* `tests/native_transform_harness.c check` builds both versions into one program, gives them random shapes, bases and layouts, and compares memory, registers, flags, the loop counter and hand-over calls. It covers formats 0–3, zero and negative counts, random sign bits, index words past their own axis's entries, records placed next to or over the inputs, and a loop counter close to a hand-over. Over two seeds of 40,000 cases on each architecture, 0 of 130,775 compared cases differed. The rest were calls the native routine correctly left to the lifted routine. Formats 1 and 3 are checked only here: play uses format 1 in 0.4 % of attract-demo calls, and the compared calls in play happened to be format 2.
* *The checker catches mistakes.* Six deliberately wrong versions were tested: a wrong flag byte in the record, a missing stack local, a wrong carry flag, a wrong loop count, a wrong shift and a wrong `edx`. The harness reported each one. A seventh did not compile and was not counted.
* *Same work and pictures.* In flights of the city route, both architectures drew the same draws, triangles, packets and shadow casters in every frame with the switch on and off. Captures of the same route frame were identical byte for byte ([picture check](#the-picture-check)).

**Limits.** Only `4875B8` is native. The projection in `489158`, which reads these records, and the face processing in `489434` are still lifted. Covering them needs the oracle to suppress run A's draws ([next work](#next-work)). *(Later on 9 December 2026: the projection was covered by a two-hook comparison instead, and was not kept because it was slower; see the [next section](#rewrite-2--native-corner-projection-measured-not-kept).)*

**Source.** `src/native_transform.c` (the routine), the dispatch in `gp_model_oracle_enter` (`src/model_oracle.c`), `tests/native_transform_harness.c` and `scripts/check_native_transform.sh`. The script builds the harness with a private copy of the lifted routine taken from the ignored `generated/` lift, into `.local/native-transform-check/`. That is why it is not a CTest target.

## Rewrite 2 · Native corner projection (measured, not kept)

*Added later on 9 December 2026.* This was the second part of stage 4 step 3: the loop in the face routine `489158` that projects a face's corners onto the screen, written by hand in C and checked byte for byte against the lifted loop. It was exact, but it was **slower** than the lifted loop, so under the [optimisation rule](DEVELOPMENT.md#optimisation-rule) it is not in the game. The game runs exactly the code it ran before: the players built without it are byte-identical to the committed ones (`f238bbb0…` on x86-64, `62741248…` on i686). The candidate is kept privately in `gp1/.local/rewrite2/projection/` (a patch against commit `c72c087`, its splice script and the extracted lifted loop) in case a later design can use it.

**What the loop does.** `489158` draws one shape's faces. For each face, the loop at `489283`–`489386` walks the face's corners. Each corner is an index word in a list at `[53DFB8]` naming a 32-byte vertex record at `[53E020]` + 32 × index, the records that the [model transform](#rewrite-2--native-model-transform) fills. The loop adds every corner's camera Z (+1Ch) to a running sum in `esi`, which the face's fade uses later. A record whose +1Eh flag is still set has not been projected yet, and the loop projects it once:

* z = `[53E010]` + Z;
* screen X = ((X × fx) >> s + `[53DFD8]`) divided by (z >> s), then halved, written at +00h, where fx is the word at `53E05C` and s the low five bits of `53E064`;
* screen Y the same with Y, the word at `53E05E`, the shift at `53E060` and the centre at `53DFC8`, written at +02h;
* depth at +10h = `[[53E030] + 8]` + ((the word at `[53E018] + 4Ah`) × Z) >> 8, and the flag cleared.

The divisions are signed and truncate towards zero, and the halving is an arithmetic shift. A zero divisor gives 0, as everywhere in the lifted code. Shared corners are projected only once: in the attract demo a face has 4.8 corners, of which 1.9 still need projecting.

**How it was built.** A splice script (`integrate_native_projection.py`, now private) added a branch before the loop in the lifted `sub_00489158` only, which called the native loop and jumped past the lifted one when it succeeded. The native loop reproduced everything the lifted loop leaves: the records, the list pointer, the last record pointer at `53DF00`, three locals in the stack frame, `eax`, `ebx`, `ecx`, `edx`, `esi`, the flags of its final comparison and one loop back-edge per corner. Like the native transform, it left a face to the lifted loop when a thread hand-over fell due inside it (93 of 1.36 million faces) or when the records it writes could overlap anything it reads (never in play).

**A new kind of oracle comparison.** The oracle for `4875B8` runs a whole routine twice. That cannot work here: `489158` goes on to draw, so a second run would draw twice. The loop itself calls nothing, though, so the comparison was split across two hooks. On a sampled face, the hook before the loop copied all tracked guest memory, ran the native loop, recorded what it changed and the registers it left, restored everything and let the lifted loop run once, for real. A second hook at the loop's exit then required the lifted loop to have changed the same bytes to the same values and left the same registers, flags and back-edge count. This works for any part of a drawing routine that calls nothing. It does not reach `489434`, which calls the drawing callbacks.

**Results.**

* *Exact.* The split oracle on attract demo 1 (x86-64, `GP_MODEL_ORACLE=489283:97`) compared 14,000 of 1,358,000 faces with no difference. Random input (`native_transform_harness project`, seed 1, 20,000 cases an architecture) compared 17,263 cases on x86-64 and 17,220 on i686 with no difference, including zero divisors, the one quotient that overflows (−2³¹ ÷ −1), lists of up to 40 corners, records placed over the list, the frame or the scale and depth words, and a loop counter close to a hand-over.
* *Slower.* Timed like the transform (five alternating rounds of a million faces; best round), in ns a face:

| Face | x86-64 lifted → native | i686 lifted → native |
| --- | --- | --- |
| 3 corners, all 3 projected | 36.5 → 43.0 (0.85 ×) | 53.0 → 65.8 (0.81 ×) |
| 4 corners, 2 projected | 30.2 → 35.0 (0.87 ×) | 43.1 → 59.6 (0.72 ×) |
| 4 corners, all 4 projected | 47.6 → 53.1 (0.90 ×) | 67.6 → 77.3 (0.87 ×) |
| 8 corners, 4 projected | 59.2 → 58.3 (1.01 ×) | 76.9 → 85.3 (0.90 ×) |

**Why it could not be faster.** Each projection does two integer divisions with a different divisor per corner, so they cannot be replaced by a multiplication, and an exact rewrite must do them too. Fitted to the timings, a projection costs about 9 ns in both versions on x86-64, and a corner that is already projected about 2.9 ns lifted against 1.3 ns native, so the native loop saves about 1.6 ns on each such corner. But it must first prove that hoisting its inputs out of the loop is safe: it scans the corner list for the range of records it will write and compares that range with everything it reads. That costs about 7 ns a face, more than it saves on a typical face. Fitting the timings to play's 4.8 corners and 1.9 projections a face gives about 32 ns lifted against 35 ns native. Even with no checks at all, the saving would be about 4 ns a face, or 15 µs of a 7.7 ms city frame at the profile's 3,400 faces a frame. No flight could see that. *(This paragraph is derived from the timing table; the 3,400 faces a frame are from the [frame-rate gap assessment](FRAMERATE-GAP-ASSESSMENT-20261209.md).)*

**Two harness mistakes found and fixed during the work.** The first timing run did not reset the loop's corner counter in the stack frame between calls, so after the first call the lifted loop processed no corners and looked six times faster than the native one. The counter is now reset, and the native loop declines a face whose counter does not start at 0, as the routine always clears it first. On i686 one random layout, a stack frame placed over the vertex records, let the lifted loop overwrite its own counter and run off the test's memory; the 32-bit build skips that layout, as the transform's harness does for its equivalents, and the 64-bit build covers it.

<a id="rewrite-2-closed"></a>

## Rewrite 2 · Closed

*Added later on 9 December 2026.* The user closed Rewrite 2 on 9 December 2026, after the native projection and the inline owner copy had been measured. Step 4, a native `489434`, was moved to separate work. This is what Rewrite 2 left in the game and what it did not do.

| Piece | Outcome | In the game |
| --- | --- | --- |
| [Model-path oracle](#rewrite-2--model-path-oracle) (`GP_MODEL_ORACLE`) | Compares a lifted routine with a replay, byte for byte and register for register. The projection work added a two-hook comparison for inner loops that call nothing | Yes, off by default |
| [Native model transform](#rewrite-2--native-model-transform) `4875B8` (step 3, first part) | Exact. The routine is 2.2–2.5 × faster on x86-64 and 1.5–2.1 × on i686. The city frame rate did not change measurably (within ±1 %, [measured](#rewrite-2-measured)) | Yes, on; `GP_NATIVE_TRANSFORM=0` turns it off |
| [Native corner projection](#rewrite-2--native-corner-projection-measured-not-kept) in `489158` (step 3, second part) | Exact but 0.72–1.01 × the lifted loop's speed | No; kept privately |
| Divisions in `487988` (rest of step 3) | Not started | — |
| [Inline owner copy](#rewrite-1--inline-owner-copy-on-i686) (a Rewrite 1 piece, measured during Rewrite 2) | Exact. i686 4.6–6.4 % faster in every section; x86-64 unresolved | Yes, i686 only |
| Native face processing `489434` (step 4) | Not started. The [city profile](#city-profile-after-the-transform) puts its possible saving at 0.5–0.9 ms of an 8.24 ms x86-64 city frame (derived) *(10 December 2026: written and measured in a harness; the derived saving is 0.15–0.23 ms, not 0.5–0.9, because the bridge's decoding and reads stay; [section](#rewrite-2--native-face-processing-measured-not-kept).)* *(11–12 December 2026: taken into the game by Rewrite 3's completion, with a direct hand-off to the bridge that removes the decoder's checked reads, which the 10 December figure left in; it is on by default and saves 12 % of a busy Max city frame on top of stage A1 ([stage A2](GPU-RESIDENT-GEOMETRY.md#stage-a2)).)* | Moved to separate work |

**Against the assessment.** The [frame-rate gap assessment](FRAMERATE-GAP-ASSESSMENT-20261209.md#rewrite-2--an-exact-native-world-pipeline) described a complete exact native world pipeline: about twice as fast in the city, and three to four months of work. Rewrite 2 as closed covers only its first pieces, and the city frame rate on x86-64 is unchanged by them within measurement error. On i686 the inline copy gives about 5 %.

**What was learned.**

* *The model path has no single large lifted routine left.* In the [profile](#city-profile-after-the-transform) its largest lifted routine, `489434`, takes 0.39 ms of the 8.24 ms city frame, and `489158` 0.22 ms. Larger costs sit outside the lifted code: the graphics driver (1.46 ms), owner reads (1.20 ms), shadow receivers (0.65 ms) and face decoding (0.55 ms). Replacing small routines one at a time gains little each.
* *Exact native code is not automatically faster.* The projection's two divisions a corner cost the same in both versions. The checks that make an exact native loop safe, such as proving that its writes cannot change its inputs, cost more than they save on a typical face.
* *Comparisons between different x86-64 builds carry a placement effect of a few per cent* ([investigation](#why-i686-gained-and-x86-64-lost)). Small gains need a same-player comparison with a switch, such as `GP_NATIVE_TRANSFORM=0`, which moves no code.

**What carries over to step 4.** The oracle and the two-hook comparison; the random-input harness pattern of `tests/native_transform_harness.c`; the city profile and the read counts; the benchmark method with a same-player switch; and the private route and tools in `gp1/.local/rewrite2/` of the `rewrite-2` worktree.

## Rewrite 2 · Native face processing (measured, not kept)

*11–12 December 2026: this routine is now in the game. Rewrite 3's completion pairs it with a direct hand-off to the bridge, which removes the checked reads this section's derived saving left in, and turns it on by default ([stage A2](GPU-RESIDENT-GEOMETRY.md#stage-a2)). The measurements below are unchanged.*

*Added on 10 December 2026.* This is step 4 of the [native model path](NATIVE-MODEL-PATH-ASSESSMENT-20261209.md#recommendation), moved to separate work when Rewrite 2 [closed](#rewrite-2--closed). The face routine `489434` was written as native C, with textured faces going straight to the native bridge. It matched the lifted routine exactly on 20,000 random cases on two architectures, and it ran the whole private city route. It is 1.3–1.6 times faster than the lifted routine per textured face. The city frame makes about 4,100 calls, though, so the derived saving is only about 0.15–0.23 ms of an 8.24 ms x86-64 city frame. That is below the 0.3 ms bar set for this step, so the work stopped there, as planned. There were no frame-rate flights, and the routine is not in the game. No game code changed. The candidate is kept privately.

**What `489434` does.** Each call prepares one face of a shape and hands it to a drawing callback.

* **Face flags.** It merges and masks the flags at `[53E048]` with `[53E04C]` and `[53E042]`.
* **Shade.** A lit face (flag 80h) takes one term per light. There are `[525718]` lights, in 15-byte records at `[53DF34]`. Each term is a Q14 dot product of the light's direction and the face normal (helper `4C2414`). Light types 2 and 4 then pass it through the light curve (`482180`) and a table at `51EB10`. The routine sums the terms into a shade and a colour (`53E004`–`53E01C`, `53E008`, `53E072`). A faded face (`[53E050]` & 4) takes its shade from `[53E06E]`. A plain face takes neither.
* **Callback.** The routine looks the shade up in the table at `[541D10]` and calls one of the callbacks in the tables at `525674` and `5256A4` (flat, gouraud and textured). Before a gouraud call it copies the face's vertex list to `53DD30` when `[53E040]` is 0.
* **Texture reference.** A textured face takes a reference on its texture descriptor (`inc word`, or `47F8B8` for a tagged descriptor) before the call. It releases the reference after the call (`47F888`), which moves the texture to the head of the cache list at `[532D58]`.
* **Other lighting path.** `[53E050]` & 3 selects a different path that ends in `48F2DC`.

**How the native routine was written.** `src/native_faces.c` (private, see below) transliterates the original instructions of the paths the city uses: lit, faded and plain faces, each flat, gouraud or textured.

* **Memory.** Every guest load and store happens in the original order, at the original address and width, through ordinary (not `volatile`) copies at `g_mem_base`. Overlapping data therefore behaves as it did, without the overlap proofs the native transform needs.
* **Registers and flags.** The registers are C variables. They are handed over exactly where the lifted code hands them over: at the callback, at the two lifted helpers still called (`4D4988` for animated textures and `47F8B8`), at a thread hand-over and at the return. The lazy flags are computed only for those points, as the last flag-setting instruction leaves them there. For example, the plain gouraud call sees the flags of an `add`, not of the `test` before it.
* **Inlined helpers.** `4C2414`, `482180` and `47F888` with `4707BC` and `471174` are inlined, including the return addresses and registers they push below the stack pointer.
* **Back-edges.** The loops come before any call, so the routine bounds their back-edges at entry (3 a light plus 1 a copied vertex word). If those back-edges could reach a thread hand-over, the lifted routine runs the call instead. The back-edges at the calls themselves are emulated exactly, hand-over included.
* **Callbacks.** The routine resolves the callback address the way `RECOMP_ICALL` does: the manual table first, then the dispatch table, then imports. It caches only the dispatch table's answers, because the manual table (movie kernels) can change. It updates the indirect-call trace.
* **Bridge hand-off.** When the target is one of the four textured callbacks the bridge takes over (`499138`, `499608`, `49B5E4`, `49B5F4`) and the bridge is active, the routine does what those callbacks' first lines do. It checks the frame, then calls `gp_native_textured_variant_entry` directly.
* **Declined calls.** In these cases nothing has been written yet and the lifted routine runs: `[53E050]` & 3; per-vertex gouraud shading (`[53E040]` non-zero); more than 32 lights; a vertex list of 256 words or more, which would overwrite the light pointer; and a guest stack that meets the globals the routine reads.

**How it was checked.** A random-input harness (`tests/native_faces_harness.c`, private) runs the lifted `489434` and the inlined helpers against the native routine from the same state. It compares every byte of the globals (51D000–543000), the page at 800000 and a 256 KiB arena. It also compares all registers, the flags, the back-edge count, hand-overs, the current-function marker and the indirect-call trace.

The callbacks, the bridge, `47F8B8`, `4D4988` and the hand-over hook are stand-ins. Each writes a digest of the state it was called with into a log in guest memory, then changes memory and registers as a lifted routine may. A difference in what either version hands them therefore shows up in the compared memory.

| Host | Cases | Compared | Of which with a hand-over | Left with a hand-over due | Declined | Differences |
| --- | --- | --- | --- | --- | --- | --- |
| x86-64, seeds 1 and 2 | 10,000 | 8,096 | 252 | 444 | 1,460 | 0 |
| i686, seeds 1 and 2 | 10,000 | 9,432 | 307 | 450 | 118 | 0 |

The first runs showed differences, but all three causes were faults in the harness, not in the routine:

* Callback addresses collided in its dispatch table. The calls were then unresolved, and the stale flags differed (the game aborts on an unresolved call).
* No descriptor sat after the copied vertex list, so both versions followed a stray pointer into memory the harness does not restore between runs.
* On i686, inputs for declined paths made the lifted routine follow pointers the harness had not mapped.

No in-play comparison was made. The model oracle cannot replay a routine that draws, and the oracle for this step (record each callback's effects in the lifted run, replay them in the native run) was to be built only if the timing paid.

**Speed in the harness.** Best of seven rounds of 200,000 calls on typical faces, with the bridge active and returning at once. The lifted column includes the dispatch-table search and the textured callback's prologue that the hand-off skips.

| Face | x86-64 lifted → native (ns) | Saved | i686 lifted → native (ns) | Saved |
| --- | --- | --- | --- | --- |
| Lit textured, 1 light | 95.5 → 73.6 | 21.9 | 128.0 → 99.9 | 28.1 |
| Lit textured, 2 lights | 137.4 → 90.7 | 46.7 | 170.1 → 114.5 | 55.6 |
| Lit textured, 3 lights, faded | 160.8 → 114.3 | 46.5 | 212.8 → 131.2 | 81.6 |
| Lit flat, 2 lights | 127.6 → 105.3 | 22.3 | 144.1 → 117.7 | 26.4 |
| Faded textured | 72.9 → 49.7 | 23.3 | 98.3 → 74.8 | 23.5 |
| Plain textured | 67.5 → 43.7 | 23.8 | 89.2 → 61.8 | 27.4 |
| Plain flat | 61.0 → 55.3 | 5.7 | 65.6 → 71.7 | −6.2 |
| Plain gouraud, 4 vertices | 69.7 → 72.8 | −3.1 | 83.7 → 83.3 | 0.4 |

**What the city calls.** A private x86-64 player with the native routine and counters ran the [city route](#city-profile-after-the-transform). A second run of the same player added a temporary per-frame column to the frame log. In the city sections the routine is called 3,583 times a frame in `city-turn` and 4,943 in `city-ahead`, about 4,130 averaged over the profiled city frames.

Over the whole route (18.2 million calls), the mix was:

* **Calls.** 98.9 % ran natively and 1.1 % were declined, all for per-vertex gouraud shading. 0.01 % were left to the lifted routine because a hand-over was due.
* **Paths.** Lit textured 84.7 %, faded textured 10.1 %, lit flat 4.0 %, faded flat 0.9 %, and gouraud and plain faces under 0.3 %.
* **Bridge.** 94 % of calls went straight to the bridge. No descriptor was tagged.
* **Lights.** 88 % of lit faces had three lights.

**Derived saving, and why it is small.** The harness savings, weighted by that mix, come to about 42 ns a call on x86-64 and about 54 ns on i686. At about 4,130 calls a city frame, that is 0.15–0.21 ms on x86-64 (0.15 in `city-turn`, 0.21 in `city-ahead`). The [profile](#city-profile-after-the-transform) agrees. The parts of a city frame that the native routine replaces cost 0.68 ms there: `489434`'s own 0.39 ms, `4C2414`, `47F888`, the dispatch search, and the textured callback's prologue. A third of that is 0.20–0.23 ms. Both estimates fall below the 0.3 ms bar, about 2–3 % of the frame. *(Derived; not flown.)*

The earlier estimate of 0.5–0.9 ms assumed that a hand-off would also save much of the bridge's guest reads and decoding. It does not. The bridge's own work is most of `489434`'s inclusive 4.46 ms: decoding 1.03 ms, drawing 1.53 ms and reading live words 0.32 ms. A native `489434` leaves that work alone. The hand-off still passes only the face's address, and the bridge decodes the face from guest memory as before. That saving would need a bridge entry that takes the face already decoded, which is a different and larger change.

**The optimisation rule.**

* **Same pictures:** exact on random input, but not checked in play or by picture capture.
* **Every system:** the same code on both architectures.
* **General gain:** derived at about 2–3 % of a city frame and not measured. Plain flat faces are slightly slower on i686.

The step stopped at its own threshold, so the rule's last test was never reached.

**Where the candidate is.** All of it is in the ignored `.local/n489434/` of the `native-489434` worktree:

* `candidate/` holds `native_faces.c`, `native_faces_harness.c`, `check_native_faces.sh`, `tracked.patch` (the entry hook for `489434` in `scripts/integrate_model_oracle.py`, the dispatch in `gp_model_oracle_enter`, the CMake source line and the evidence file) and the hooked lift unit `recomp_0087.with-hook.c`.
* The players, the counting flights (`flights/count64`, `flights/count64b`) and the working notes (`NOTES.md`) are alongside.

To restore it:

1. Copy the three files back to `src/`, `tests/` and `scripts/`.
2. Apply `tracked.patch` with `git apply`.
3. Run `python3 -B scripts/integrate_model_oracle.py`, then `python3 -B scripts/integrate_register_handoffs.py`.
4. Run `scripts/check_native_faces.sh` (in a worktree without the private toolchain, set `CC32` to the main checkout's `tools/cc32`).

It would turn on with no setting; `GP_NATIVE_FACES=0` turns it off, and `GP_NATIVE_FACES_STATS=1` prints the counts.

**What keeping it would need.**

* The user's go-ahead for frame-rate flights, the same player on and off.
* An in-play comparison that replays the callbacks' recorded effects.
* A picture check.

## Rewrite 3 · World-geometry survey

A GPU-resident world keeps every shape's geometry in GPU buffers and draws each object with one matrix. Before designing those buffers, the survey measures what they would have to hold. `GP_WORLD_SURVEY=1` records, at every call of `4875B8`, the shape record (`eax`), its format (`[shape+2] & 3`), its vertex-data pointer (`[shape+0x22]`) and a hash of the 0x26-byte record. Every 1,000 game passes it prints per game pass how many shapes were transformed and how many were distinct, how many distinct shapes the run used, how many were seen in more than one pass, how many changed their record or data pointer while in use, and the calls by format. It only reads guest memory; the transform and the pictures are unchanged. Game passes are counted through `gp_native_engine_game_pass_observer`, a new one-observer hook in `engine_bridge.c`. It also registers an exit report, but the game usually leaves through `ExitProcess`, which ends the process without running `atexit` handlers, so the periodic lines are the ones to read.

**What the survey found** (9 December 2026, the first readings):

| Run | Game passes | Transforms a pass (most) | Distinct shapes a pass (most) | Shapes in the run | In more than one pass | Changed while in use | Formats 0/1/2/3 |
| --- | ---: | --- | --- | ---: | ---: | ---: | --- |
| Attract demos, x86-64 | 6,000 | 81.4 (257) | 20.9 (62) | 205 | 204 | 12 | 0 / 2,147 / 486,479 / 0 |
| City route to `city-ahead`, i686 | 8,000 | 99.4 (865) | 23.3 (74) | 101 | 99 | 0 | 0 / 0 / 795,090 / 0 |

Almost every shape is reused from pass to pass, so geometry uploaded once would be drawn many times. A world-geometry buffer would hold about a hundred to two hundred shapes. Nearly every call is format 2, so format 2 is the one that matters most to Rewrite 2's native transform. The 12 changed shapes in the demos must be re-uploaded when their record or data changes.

Drawing from GPU buffers is not started. It cannot be exact (see the [assessment](FRAMERATE-GAP-ASSESSMENT-20261209.md#rewrite-3--gpu-resident-world-geometry-as-woj-does-it)), so the user must accept its picture difference before it is built as an option. *(11 December 2026: the user asked for the rewrite to begin. The [GPU-resident geometry plan](GPU-RESIDENT-GEOMETRY.md) shows that the faces can be made resident while every vertex keeps the original's integer screen position. That part is exact. Only moving positions to the GPU as well (its Phase B) needs a picture decision. The survey above watched `4875B8` only, so it covers models but not city cells, which take about two thirds of the world pass at Max.)*

## Switches

All are environment variables for developers. None is a player setting, and none is read from or written to an INI file. The rewrites are on by default; the oracles and the survey are off by default.

| Variable | Values | Effect |
| --- | --- | --- |
| `GP_OWNED_READS` | `0` | Send every engine read through `hle_vm_read` again (the code before Rewrite 1), so one player can compare both paths |
| `GP_TEXTURE_MEMO` | `0` | Take the full texture identity lookup for every indexed face, as before Rewrite 1 |
| `GP_READ_ORACLE` | `1` | Compare every engine read with the checked path; stop on a difference |
| `GP_MATERIAL_ORACLE` | `1` | Compare every texture identity memo hit with the full lookup; stop on a difference. *Later on 11 December 2026:* with `GP_RESIDENT_WORLD=1` it also reruns the material events for every hit of the [material memo](GPU-RESIDENT-GEOMETRY.md#the-material-memo) and stops on a difference in the events, end state, transition count or result |
| `GP_MODEL_ORACLE` | `4875b8[:every]` | Compare one call in `every` (default 97) of `4875B8` with a replay; stop on a difference unless `GP_MODEL_ORACLE_CONTINUE` is set. *(Since the native transform, later on 9 December 2026: the replay is the native transform, or the lifted routine with `GP_NATIVE_TRANSFORM=0`.)* |
| `GP_NATIVE_TRANSFORM` | `0` | Run the lifted `4875B8` for every call instead of the [native model transform](#rewrite-2--native-model-transform); logs `[native-transform] off` once (added later on 9 December 2026) |
| `GP_GUEST_DUMP_DIR`, `GP_GUEST_DUMP_PASSES` | a directory; `N[,N…]` game passes | Write every tracked guest memory range at the end of those game passes to `DIR/guest-N.bin`, for finding where two runs' game state first differs. Each range is its start and size (little-endian 32-bit) followed by its bytes, about 50 MB a dump. Nothing is written unless both are set (added later on 9 December 2026) |
| `GP_WORLD_SURVEY` | `1` | Print the world-geometry survey every 1,000 game passes |
| `GP_RESIDENT_SURVEY` | an absolute file path | Rewrite 3 stage A0: write one CSV row per game pass counting the two world face loops' objects and faces and what A1 could take ([results](GPU-RESIDENT-GEOMETRY.md#stage-a0-results-11-december-2026); added 11 December 2026). `GP_RESIDENT_SURVEY_DEBUG=N` also prints `N` city cells in detail |
| `GP_RESIDENT_ORACLE` | `1` | Rewrite 3 stage A1: compute each city cell's faces and end state before the ordinary face loop, then compare with what the bridge decodes and the loop leaves; print the first differences and counts every 1,000 game passes ([oracle](GPU-RESIDENT-GEOMETRY.md#the-draw-oracle); added 11 December 2026). Later that day it also compares the loop's back-edges and texture cache list ([new checks](GPU-RESIDENT-GEOMETRY.md#the-oracles-new-checks)) |
| `GP_RESIDENT_WORLD` | `1` | Rewrite 3 stage A1: draw every city cell the ordinary face loop would draw without the lifted loop, through the bridge's own submission, with the loop's guest side effects; a declined cell runs the lifted loop; prints counts every 1,000 game passes. Off by default; with `GP_RESIDENT_ORACLE` also set, the oracle runs instead ([resident path](GPU-RESIDENT-GEOMETRY.md#stage-a1-resident-path-11-december-2026); added 11 December 2026) |
| `GP_RESIDENT_STACK_LOG` | an absolute file path | Rewrite 3 stage A1, with `GP_RESIDENT_ORACLE`: a measuring run, not a check. For game passes 6,000 to 6,009 it fills 4,096 bytes of guest stack below each city cell's call with a pattern, lets the lifted loop run, and writes the bytes before and after to the file. It then puts back every byte still at the pattern, so a byte the loop happened to write with the pattern value is restored too, and guest state can differ from an unlogged flight ([the stack the loop leaves](GPU-RESIDENT-GEOMETRY.md#the-stack-the-loop-leaves); added later on 11 December 2026) |
| `GP_CASTER_INDEX` | `0` | Restore the linear shadow-registry and caster scans, the full pose search and the late Medium-tier rejection (added 9 December 2026 with the [traffic density changes](TRAFFIC-PERFORMANCE-20261209.md#switch)) |

## The picture check

**Method.** The rule asks for a pixel comparison against the previous code. Each check ran attract demo 1 through `scripts/verify_attract.py` (software Mesa on a private Xvfb display, private HOME, configuration and saves, silent audio, 640 × 480) with the fixed game clock `GP_BENCH_STEP_MS=7`. `GP_BLOOM_CAPTURE_DIR` captured world frame 600 as `world-before.ppm`, `emission.ppm`/`.pfm` and `world-after.ppm`. The fixed clock makes every build repeat itself exactly: two runs of the baseline gave byte-identical captures, and so did two runs of each new build. No frame time was read or reported.

**Same player, rewrites on against off.** `GP_OWNED_READS=0` and `GP_TEXTURE_MEMO=0` put back exactly the paths the rewrites replaced, so one player compares both with nothing else changed. Every such pair gave byte-identical captures. With every oracle on (`GP_READ_ORACLE`, `GP_MATERIAL_ORACLE`, `GP_MODEL_ORACLE=4875b8:97`, `GP_WORLD_SURVEY`) the capture was also identical to the plain run, and no oracle reported a difference. This is the comparison that answers the rule: **the rewrites draw identical pixels.**

**Across builds, one effect sprite moves.** Against the baseline player (`3f0396ed…`), every new build drew the frame identically except one effect sprite at the left edge, a purple engine glow drawn in a different phase of its animation (1,251 pixels, largest step 133). Chasing it showed that it is not caused by the rewrites:

* Builds with the rewrites switched off, and a build with the oracle hook removed as well, drew the same moved sprite.
* Two builds that differ only in code that never runs in these checks (an unused thread-local variable and an uncalled function in the runtime) landed on different sides: one drew the baseline's sprite, the other the moved one.
* Every lifted routine is identical machine code in every build, except `4875B8`, which gained the dormant hook.
* Pinned to one CPU, the whole scene shifted against the unpinned runs for both players, but the two players still differed only in that sprite. Thread timing is not the cause.
* Initialising every local variable in the runtime and renderer libraries (`-ftrivial-auto-var-init=pattern`, then `zero`) left the picture unchanged. Uninitialised locals there are not the cause.

So the demo's state at frame 600 already depends on something in how the program is laid out. One sprite's phase records it. The rewrites neither cause it nor change it. The source of that dependence is not yet identified; it is recorded as [next work](#next-work). *(Later on 9 December 2026: it depends on the run, not on the layout; see the next paragraph.)*

**Where the moving sprite comes from (later on 9 December 2026).** The native transform at first seemed to move the same sprite. One player (`f238bbb0…`) drew `world-after` `72bc1956…` with the native transform and `0530f043…` with `GP_NATIVE_TRANSFORM=0`, and each side repeated itself. The oracle and the harness had found the two versions identical, so the cause had to be outside the transform. It was traced in three steps:

1. *Guest dumps.* `GP_GUEST_DUMP_PASSES` saved every guest range at game passes 1–600 with the switch on and off. From the first game pass on, the game clock (the accumulator at `0x52511C` and the target time at `0x50AFE0`) was exactly one fixed step, 7 ms, ahead with the switch on, and stayed so. Two runs with it off agreed with each other. The rest of the difference was ordinary run-to-run noise: the original frame-rate counter, which reads the real clock, differed as much between the two off runs.
2. *A clock trace.* A temporary patch logged the game clock at every presented frame. The patch was kept privately and not committed. The game resets its clock during the attract demo's mission load. In some runs the reset comes just before the last loading-screen frame is presented. That present then advances the fixed benchmark clock by 7 ms, so the first game frame reads 7 ms and the simulation takes one more 16 ms step. In other runs the reset comes just after that frame, and the first game frame reads 0. Every frame was presented by the same thread. Before the game, no guest code read `GetTickCount`, and `timeGetTime` followed the fixed clock. Sound play positions, which move in real time, were not traced.
3. *The same player, the same setting.* The trace player drew `72bc1956…` with the native transform on. With it off, it drew `0530f043…` in one run and `72bc1956…` in the next. An earlier trace build drew `72bc1956…` both on and off.

So which side a run lands on is decided while the mission loads, before any model is transformed. Neither the build nor the transform decides it. A build usually repeats its side, which is why it looked like a property of the build. The engine glow's animation follows the game clock, so one step shows as a different phase. In the city flights below, the same kind of one-frame difference at the mission start appears as 1,644 or 1,645 frames before `city-turn`. Both counts occurred for the same x86-64 player with the same setting. What orders the reset against the last loading frame is not yet known. **Lead, unchecked:** sound. The DirectSound layer moves its play positions in real time, and the game streams sound by polling them and waiting for position notifications ([video export assessment (reference)](HISTORICAL-REFERENCES.md#ref-8d3c940fd99a)). A guest thread waiting on real time is the other candidate ([next work](#next-work)). For picture checks this means: compare captures only where the two runs' game clocks agree. The dumps or the trace show this. On the city route it means the same number of start frames. An earlier version of the runtime change touched the hand-over code in `hle_yield`, `hle_block_begin` and `hle_block_end`. Those functions are now byte for byte the baseline's machine code, because neither the owner reads nor the oracle needs them changed.

**i686 and the city route.** `verify_attract.py` reads the game's memory through an observer that supports only the 64-bit host, so the i686 player cannot run it. Instead, one flight per player and setting on a private copy of the T43 route (`bench_shadows.py run --mode hard --step-ms 7`, ending after `ground`) captured bloom frame 1800, early in the city turn, at 1920 × 1080. The capture counts world frames, but the mission start took 1,644 game frames before `city-turn` in two of the flights and 1,645 in the other two, so the captures fell on two different route frames. Captures of the same route frame were identical byte for byte across both the setting and the architecture: x86-64 with the rewrites on matched i686 with them off (1,644), and x86-64 with them off matched i686 with them on (1,645). Four more i686 flights gave a direct same-player comparison: one with the rewrites on and two with them off fell on route frame 1,644, and all three captures were byte-identical to each other and to the x86-64 capture of that frame (`world-after` `93579b8c…`); the fourth, rewrites on, fell on 1,645 and matched the 1,645 captures (`8cab9bd8…`). The two route frames differ only in small clusters of moving traffic and effects (18,954 pixels). In the timed flights below, every timed section also drew the same draws, triangles, packets and shadow casters, frame for frame, with the rewrites on and off on both architectures. A capture on this route is therefore comparable only between flights whose mission start took the same number of frames; count them in `frames.csv` (`phase` `game` before `city-turn`).

## Measurements

*(9 December 2026, after the user approved frame-rate checks.)* Two series on the workstation, both with the [recommended method](BENCH-DETERMINISM-20261209.md#recommended-method): `bench_shadows.py matrix` at 1920 × 1080 on the NVIDIA GPU, the fixed game clock (`--step-ms 7`), the game pinned to one L3 cluster (`--cpus 3-5,9-11`), and baseline–candidate–candidate–baseline order, four flights a side. The route is a private copy of [t43-mission1.txt](../bench/t43-mission1.txt) that ends after `ground`, because the full route's `forward` section has a 10.5-second loading frame on these players. Fixed-clock frame rates form their own series: compare them with each other, not with real-time flights.

* **Same player, rewrites off against on.** The installed player with `GP_OWNED_READS=0 GP_TEXTURE_MEMO=0` (passed with `matrix --baseline-env`, see [testing](TESTING.md#developer-switches-in-benchmark-flights--9-december-2026)) against the same player with its defaults, hard vehicle shadows.
* **Old players against new.** The stage 3 players (`3f0396ed…`, `a0a174be…`) against the installed ones, with hard shadows and with shadows off. This is the gain a player sees.

| City section, FPS | x86-64 rewrites off → on, hard shadows | x86-64 old → new, hard shadows | x86-64 old → new, no shadows | i686 rewrites off → on, hard shadows | i686 old → new, hard shadows | i686 old → new, no shadows |
| --- | --- | --- | --- | --- | --- | --- |
| `city-turn` | 123.7 → 133.0 (+7.5 %) | 124.6 → 131.8 (+5.8 %) | 153.3 → 162.1 (+5.7 %) | 86.9 → 95.6 (+10.0 %) | 86.6 → 95.5 (+10.2 %) | 103.4 → 115.5 (+11.7 %) |
| `city-ahead` | 95.8 → 103.6 (+8.1 %) | 97.1 → 103.4 (+6.5 %) | 116.8 → 123.7 (+5.9 %) | 67.6 → 74.5 (+10.3 %) | 67.4 → 74.2 (+10.1 %) | 78.2 → 88.4 (+13.1 %) |

Every flight passed `bench_shadows.py`'s checks. Within each architecture and shadow mode, every flight drew the same draws, triangles, packets, shadow casters and groups in every frame of the timed sections (the last one, `ground`, differs only in how many frames it lasts before the quit), so both sides did the same work and only its cost changed. Outside the city the gain is similar or larger (`sky` +9.9 % and +12.6 %, `ground` +9.5 % and +12.3 % in the same-player series).

**What the numbers mean.**

* A city frame is 0.35–0.63 ms shorter on x86-64 and 1.0–1.5 ms shorter on i686, about 0.16–0.21 µs and 0.46–0.52 µs a draw. The gain scales with the number of draws, as a per-face saving should.
* i686 gains more, as the assessment predicted: every per-face cost is higher in the i686 build (2.7 µs a face against 1.85 on x86-64 in the assessment), and the rewrites remove part of it.
* The old players run within 1 % of the new ones with the rewrites switched off. On x86-64 the new player with the switches off is about 0.06 ms a frame slower than the old player (its switch checks, the dormant oracle hook and the rest of the new code; not separated), so the same-player series overstates the x86-64 gain slightly (0.25 µs a draw).
* The [assessment](FRAMERATE-GAP-ASSESSMENT-20261209.md#rewrite-1--exact-fast-paths-in-the-bridge-and-legacy-submission) predicted about 0.31 µs a face on x86-64 and 0.45 µs on i686. i686 matches; x86-64 gained about half to two thirds of the prediction old against new (four fifths in the same-player series).
* A `--parts` pair locates the saving. The bridge part, which does the engine reads and texture lookups, is 0.46–0.48 ms shorter in the city on x86-64 and 0.87–1.12 ms shorter on i686. That meets the assessment's gate, a bridge saving of at least 0.3 ms on x86-64. The other parts change by less than 0.2 ms.

**Not measured yet: the T43.** The laptop runs its flights from the USB kit (`sh play.sh bench-gp1`), which carries older players. On the 6 December field runs it paid about 19.5 µs a face, so the saving there cannot be read off the workstation's.

The [development record](DEVELOPMENT.md#framerate-rewrites-measured) has the exact builds and commands; the [evidence file (reference)](HISTORICAL-REFERENCES.md#ref-2ea21013b164) has every flight's frame rate per section.

<a id="rewrite-2-measured"></a>

**Rewrite 2's native model transform (later on 9 December 2026).** Same player, `GP_NATIVE_TRANSFORM=0` on the baseline side (`matrix --baseline-env`), hard shadows. The method is as above: 1920 × 1080 on the NVIDIA GPU, `--step-ms 7`, `--cpus 3-5,9-11`, the private route ending after `ground`, and two ABBA blocks, so four flights a side on each architecture. Players `f238bbb0…` (x86-64) and `62741248…` (i686).

| Section, FPS | x86-64 lifted → native | i686 lifted → native |
| --- | --- | --- |
| `city-turn` | 130.6 → 130.7 (+0.1 %) | 96.4 → 97.0 (+0.6 %) |
| `city-ahead` | 102.3 → 102.0 (−0.3 %) | 75.6 → 75.2 (−0.5 %) |
| `ground` | 569.3 → 574.7 (+1.0 %) | 427.5 → 430.3 (+0.7 %) |
| `dive` | 394.3 → 400.1 (+1.5 %) | 292.8 → 293.0 (+0.1 %) |

All 16 flights passed `bench_shadows.py`'s checks and drew the same work in every frame of every timed section. **The frame rate did not change measurably.** The individual flights of one side spread over about 1–2 %, and every change is inside that spread. That agrees with the estimate: the routine is 1.5–2.5 times faster, but at 81–99 calls a game pass it is only about 0.05–0.1 ms of a 7.7 ms (x86-64) or 10.3 ms (i686) city frame. The change is exact, and the routine is faster on both architectures, so it stays on. Its value for frame rate is as the first native piece of the model path: the projection and the face processing (stage 4 steps 3 and 4) can build on it.

<a id="city-profile-after-the-transform"></a>

**Where a city frame's time goes after the native transform (later on 9 December 2026).** Before step 4, one flight of the same private route ran the committed x86-64 player (`f238bbb0…`, hard shadows, fixed clock) under the private stack sampler, which records the call stack every 2 ms of CPU time. The sampler slows the game, so these figures show where time goes, not frame rates. Only frames that drew the city count: 2,858 frames of `city-turn` and `city-ahead`, with 2,579 draws, 4,558 packets and 10,808 triangles a frame. They took 8.24 ms of CPU each, 6.61 ms of it in the world pass.

| Where the time goes | ms a frame |
| --- | ---: |
| Graphics driver | 1.46 |
| Reads of guest memory by native code (`hle_vm_read_owned`, `read_memory` and the library copy they call) | 1.20 |
| Vehicle-shadow receivers (`gp_native_shadow_surfaces_add_pair`, `…_index`) | 0.65 |
| Face decoding arithmetic (`decode`, `decode_face`) | 0.55 |
| Lifted per-face processing `489434` | 0.39 |
| Lifted face loop `489158` | 0.22 |
| Draw packing (`draw_packet`) | 0.24 |
| Lifted linked faces `48866C` | 0.16 |
| Textured-face material events and bridge entry | 0.29 |
| Q14 dot product `4C2414` | 0.09 |
| Native transform `4875B8` | 0.05 |

Each row is self time, the samples taken inside the named functions; the rest of the frame is spread over many smaller functions. The guest reads were split by caller: the textured-face decoder 0.45 ms, the textured-face bridge entry (material, fog and blend words) 0.30 ms, the linked-face decoder 0.10 ms and the depth-scale lookup 0.09 ms.

**Counting the reads.** A private player with counters in `hle_vm_read_owned` flew the same route: 616.6 million owner reads, 47 a draw. All but 54 found their range in the cache that Rewrite 1 added, and more than half were single 4-byte words. A read therefore costs about 10 ns, and that time is spent in the read path itself: the indirect call from the decoder, the checks, the call that asks whether the thread holds the machine, the cache lookup and a library copy of a few bytes. The lock and the range search that Rewrite 1 removed are no longer part of it.

**What this means for step 4.** A native `489434` with a direct hand-off to the bridge could remove most of the lifted per-face time (0.39 ms, plus 0.09 ms in `4C2414`), much of the textured faces' guest reads (about 0.75 ms) and some of the decoding (0.55 ms), because the vertices would arrive without being read back from guest memory. Live state such as material, fog and blend words would still be read. Using the assessment's fractions this is about 0.5–0.9 ms of the profiled 8.24 ms frame, the same as its estimate. *(Derived from the profile; not measured.)* *(10 December 2026: wrong for the hand-off as built. The bridge still decodes each face from guest memory, so the reads and decoding stay; a native `489434` measured in a harness derives to 0.15–0.23 ms. [section](#rewrite-2--native-face-processing-measured-not-kept).)*

<a id="inline-owner-copy"></a>

**An inline copy for owner reads: faster on i686, slower on x86-64, not kept (later on 9 December 2026).** Since the reads' time is in the read path, the first thing tried was the copy at its end. `hle_vm_read_owned` (in the pinned runtime, `patches/pcrecomp-owner-reads.patch`) ends a cached read with a library `memcpy` whose size is known only at run time. The candidate copied up to 32 bytes inline instead, with two overlapping loads and stores for each size class, so exactly the same bytes arrive. A direct test of every size from 0 to 64 at every alignment of source and destination found the copy exact and found no byte written outside the destination, on both hosts. The runtime's existing random read test also passed on both.

In the sampled profile the guest-read time fell only from 1.20 to 1.15 ms a frame, and the frame's total CPU time did not fall (8.24 → 8.28 ms). *(Corrected later on 9 December 2026. This first said 0.86 ms: the candidate's samples had been named using the committed player, rebuilt in the same place, so some of its read-path samples counted as other functions. Named against the saved candidate player, the library copy's 0.27 ms moved into `hle_vm_read_owned` (+0.23 ms).)* So the change was flown in an ABBA matrix: the method as above, with copies of the committed players as baseline (`f238bbb0…`, `62741248…`) and the candidate players (`395c36a4…`, `f105dc47…`), two blocks and eight flights an architecture.

| Section, FPS | x86-64 committed → inline copy | i686 committed → inline copy |
| --- | --- | --- |
| `city-turn` | 135.4 → 133.5 (−1.4 %) | 98.6 → 103.8 (+5.4 %) |
| `city-ahead` | 105.7 → 103.4 (−2.2 %) | 77.0 → 80.6 (+4.6 %) |
| `ground` | 583.4 → 590.5 (+1.2 %) | 436.9 → 459.0 (+5.1 %) |
| `dive` | 406.3 → 407.3 (+0.2 %) | 297.7 → 316.6 (+6.4 %) |

Every flight of a side agreed with the others to within about 1 % (`city-turn` 135–137 against 133–134 FPS on x86-64, 98–99 against 103–104 on i686), so both changes are real. On i686 every section gained 4.6–6.4 %. On x86-64 the city lost 1.4–2.2 % while `ground` gained 1.2 %. Why the x86-64 city is slower was not investigated. The x86-64 C library's copy may simply be cheap enough there, and moving code changes the layout of the rest of the binary. *(Investigated later on 9 December 2026: [the copy is faster on x86-64 too, and the loss came from where the code after it landed](#why-i686-gained-and-x86-64-lost).)*

All 16 flights passed `bench_shadows.py`'s checks. Fifteen drew the same work in every frame of every section after `intro`, whose length varies from run to run. One i686 candidate flight (`32-hard-r1-2-candidate`) drew different traffic from frame 585 of `load` to the end: different draws and shadow casters, so its game state had drifted. The other three i686 candidate flights matched the baselines frame for frame. A copy that delivers the same bytes cannot change the game's logic by itself. A faster frame can, if some game state depends on real time, as the attract demo's clock order does ([picture check](#the-picture-check)). That is an **untested explanation**. The drifted flight's frame rates were within the other candidates' range, so it did not cause the i686 gain.

**Decision.** As one change for every system the inline copy fails the rule: it is not faster across the board, because the x86-64 city lost up to 2.2 %. It is not in the game; the change is kept privately as `.local/rewrite2/owner-copy/inline-owner-copy.patch`. Using it only in the i686 build would give the same bytes and the gain on i686 without the x86-64 loss. But it would be a per-architecture path, and the drifted flight should be explained first. Both are for the user to decide. *(Later on 9 December 2026 the user decided: the copy is [in the game on i686 only](#rewrite-1--inline-owner-copy-on-i686); the drifted flight remains unexplained.)*

<a id="why-i686-gained-and-x86-64-lost"></a>

**Why i686 gained and x86-64 lost (investigated later on 9 December 2026, at the user's request).** Three measurements answer it.

*1. The read path timed on its own.* A private benchmark built `guest_mem.c` in each version with each player's own compiler and flags (x86-64: `-O3`, position-independent; i686: `-m32 -march=pentium-m -O3`, not position-independent, as the players are). The machine-held check sat in a separate file, as in the game, and reads went through a function pointer, as the bridge's do. It times 10.5 million owner reads, best of seven rounds, on one core. The *pattern* run repeats one textured face's 20 reads, with the sizes and ranges the bridge uses. The *random* run draws sizes from the counted mix.

| ns a read | x86-64 committed → inline copy | i686 committed → inline copy |
| --- | --- | --- |
| Face pattern | 6.94 → 6.26 | 8.84–9.34 → 6.36–6.50 |
| Random sizes | 12.76 → 11.98 | 18.61–20.50 → 13.70–13.75 |

The inline copy is faster on both architectures, by 0.7–0.8 ns a read on x86-64 and 2.4–6.8 ns on i686. Both players call the C library's `memcpy` through the procedure linkage table, but a small copy costs more on i686. Why was not measured; likely causes are that the arguments go on the stack and that the 32-bit library's copy routine does more work before copying a few bytes than the 64-bit one. A city frame makes about 120,000 owner reads (47 a draw), so the benchmark predicts 0.3–0.8 ms a frame on i686, which matches the 0.51 ms measured (10.14 → 9.63 ms at `city-turn`). On x86-64 it predicts about 0.09 ms, roughly +1 %. *(The per-frame figures are derived.)*

*2. What else changed in the binary.* The copy made `hle_vm_read_owned` 197 bytes longer on x86-64 (713 → 910 bytes). Nothing before it moved, including all lifted code and the native bridge. The 1,105 functions linked after it, the rest of the runtime such as `recomp_lookup`, `hle_machine_held` and `hle_call_guest`, moved 192 bytes, three whole cache lines. On i686, 1,337 functions moved 400 bytes.

*3. Two control players*, flown against the committed x86-64 player in ABBA matrices like the one above (two blocks, eight flights each):

* `control` (`479d9101…`): the committed source plus 192 bytes of unused padding after `hle_vm_read_owned`. Every function moves exactly as in the candidate, but reads are unchanged.
* `cand4k` (`5b1d3e50…`): the candidate plus padding, so that the code after the read function moves a whole 4 KiB page instead of 192 bytes and keeps its offset within each page.

| x86-64, FPS change against the committed player | `city-turn` | `city-ahead` | `ground` | `sky` | `dive` | `climb` | `intro` | `load` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Candidate: copy, later code moved 192 bytes | −1.4 % | −2.2 % | +1.2 % | +0.6 % | +0.2 % | −1.6 % | −1.5 % | −1.8 % |
| `control`: no copy, later code moved 192 bytes | 0.0 % | −0.7 % | −1.5 % | +0.5 % | −1.0 % | +0.2 % | −0.3 % | −0.4 % |
| `cand4k`: copy, later code moved one page | +2.0 % | +2.3 % | +1.6 % | +1.9 % | +1.3 % | +1.7 % | +1.9 % | +1.5 % |

All 16 control flights drew identical work in every frame, and within each side the flights agreed to within about 2 %.

**What this shows.** With the later code at its original offset within each page, the copy made x86-64 faster in every section, by 1.3–2.3 %. The candidate and `cand4k` run identical code and differ only in where the later runtime code sits, yet they are 3.4–4.5 % apart in the city. Moving that code by the same 192 bytes without the copy changed sections by −1.5 to +0.5 % (`control`). So on x86-64 on this machine, where code lands can move a frame rate by a few per cent, as much as the copy's own effect, and the cost of a given placement depends on the code around it. The candidate's x86-64 loss was a placement effect, not a cost of the copy. On i686 the copy's gain, about 5 %, is larger than that and matches the benchmark's prediction. Whether i686 placement contributes was not tested.

*(Corrected later on 9 December 2026. The sentence "The candidate's x86-64 loss was a placement effect, not a cost of the copy" goes further than these measurements. `control` and the candidate place every function except the read function itself at the same addresses, so the copy is their only difference. Comparing them through the committed player, from the two matrices flown about 40 minutes apart, the copy was slower than `control` at `city-turn` (−1.4 %), `city-ahead` (−1.5 %), `climb` (−1.8 %), `load` (−1.4 %) and `intro` (−1.2 %), and faster at `ground` (+2.7 %), `dive` (+1.2 %) and `sky` (+0.1 %). These figures are derived, not flown side by side. `cand4k`'s gain cannot be separated from its own placement, because no player without the copy was flown at that placement. So in play the copy's x86-64 effect is **unresolved**: these flights neither show that the copy costs time nor rule it out. A direct comparison at five matched placements was built and started, and the user stopped it before its first matrix finished. It gave no result ([record](DEVELOPMENT.md#i686-owner-copy-kept)). The isolated timing above, in which the copy is faster on both architectures, stands.)*

Which part of the processor makes placement matter could not be measured. It could be the instruction cache, the micro-op cache or the branch predictor, all of which are indexed by code address. Hardware counters were unavailable: the kernel setting `perf_event_paranoid` is 4, which blocks them for ordinary users.

**Consequences.**

* *For this change.* The copy is a gain on both architectures. *(Corrected later on 9 December 2026: on its own the read path is faster on both; in play the x86-64 effect is unresolved, as the correction above explains. The user kept the copy [on i686 only](#rewrite-1--inline-owner-copy-on-i686).)* Shipping it padded to the one placement that measured well here would be tuning to this processor, which the optimisation rule excludes. Any later change to the runtime would move that code again anyway. A fair verdict on x86-64 needs a comparison averaged over several placements: for example, four paddings on each side, flown in ABBA order. The candidate remains out of the game until then.
* *For earlier and later measurements.* Comparisons between two different binaries on x86-64 carry a placement effect of this size, a few per cent. The native transform's ±1 % ([measured](#rewrite-2-measured)) is within it. Rewrite 1's 6–13 % is well above it. A same-binary comparison with a switch, such as `GP_OWNED_READS=0`, is free of it, because the code does not move.

## How the optimisation rule is met

| Change | Same pictures | Every system | General gain |
| --- | --- | --- | --- |
| Owner reads | Same bytes read, so the same draws; checked by the read oracle and by the same player with `GP_OWNED_READS=0` (identical pixels) | Both architectures and every renderer; the i686 flat host has its own implementation of the same rule | Removes a lock and a table search from about 20 reads a face, on any CPU |
| Texture identity memo | Same texture and link; checked by the material oracle and by the same player with `GP_TEXTURE_MEMO=0` (identical pixels) | Every renderer and architecture | Removes two hash lookups and a slot resolution a face |
| Colour scan removal | Argument ignored by its only consumer | Every system | Removes a per-vertex comparison loop |
| Native model transform (added later on 9 December 2026) | Every byte and register the lifted routine leaves, checked by the oracle in play (20,000 compared calls on x86-64, 8,000 on i686) and on 160,000 random cases. Byte-identical captures of the same route frame on and off, and the same work in every frame. The attract-demo sprite difference is [explained](#the-picture-check) and is not caused by the transform | Both architectures and every renderer; the same C code, with no reduced path. Calls it cannot prove safe run the lifted routine, which is exact | The routine is 2.2–2.5 × faster on x86-64 and 1.5–2.1 × on i686, from removing the runtime's per-access and flag emulation, which any CPU pays. The city frame rate on the workstation did not change measurably (within ±1 %), because the routine is a small part of the frame ([measured](#rewrite-2-measured)) |
| Native corner projection (later on 9 December 2026; not kept) | Exact: 14,000 faces compared in play and 34,483 random cases, with no difference | Both architectures | **Not met.** 0.72–1.01 × the lifted loop's speed, so it was taken out ([section](#rewrite-2--native-corner-projection-measured-not-kept)) |
| Inline copy in owner reads (later on 9 December 2026; not kept) | Same bytes: every size from 0 to 64 at every alignment tested on both hosts | Same code on both architectures | **Not met as measured.** i686 city +4.6–5.4 %, but the x86-64 city −1.4–2.2 % ([section](#inline-owner-copy)). *(Investigated later the same day: the x86-64 loss came from where later code landed. With that code moved a whole page instead, the same copy was 1.3–2.3 % faster on x86-64. An x86-64 verdict needs a comparison averaged over placements ([why](#why-i686-gained-and-x86-64-lost)).)* *(Corrected later still: in play the x86-64 effect is unresolved, not shown to be a gain.)* |
| Inline owner copy, i686 only (later on 9 December 2026; kept by the user's decision) | Same bytes for every read: every size from 0 to 64 at every alignment tested. No picture capture was made for this change | Every 32-bit system runs the same code. The 64-bit build keeps `memcpy`, a per-architecture choice by the user between two paths that deliver identical bytes | i686 4.6–6.4 % faster in every section on the workstation, from removing a 32-bit library call for a few bytes, which any processor running the i686 build pays. T43 not measured ([section](#rewrite-1--inline-owner-copy-on-i686)) |
| Native face processing `489434` (10 December 2026; not kept) | Exact on 20,000 random cases on both architectures; not compared in play and no picture capture | Same code on both architectures | **Not shown.** 1.3–1.6 × faster a textured face in a harness, but derived at only 0.15–0.23 ms of an 8.24 ms city frame, below the step's 0.3 ms bar, and not flown ([section](#rewrite-2--native-face-processing-measured-not-kept)) |
| Oracle, survey | Off by default; unset, one branch at a routine entry. On, identical pixels | — | Tools, not optimisations |

Nothing has been timed, at the user's request. The gain must be measured, on the workstation and the T43, when the user permits frame-rate testing. *(Later on 9 December 2026: [measured](#measurements) on the workstation, 6 % faster in the city on x86-64 and 10–13 % on i686, with identical work in every frame. The T43 is still to be measured.)*

## How it was checked

See the [development record](DEVELOPMENT.md#framerate-rewrites-start) for the builds, commands and results.

## Next work

1. Measure Rewrite 1 on the T43: a USB kit whose `bench-gp1` flies the installed i686 player twice, with and without `GP_OWNED_READS=0 GP_TEXTURE_MEMO=0`, plus a `GP_FRAME_PARTS` pair. *(The workstation part of this item was done on 9 December 2026: [measurements](#measurements).)*
2. Rewrite 2, stage 4 step 3: write the native `4875B8` (formats 0–2) as a candidate and run it under `GP_MODEL_ORACLE` until zero differences, then the projection in `489158`. *(The native `4875B8` was done later on 9 December 2026: [section](#rewrite-2--native-model-transform). The projection in `489158` and the divisions in `487988` remain.)* *(Later still: the projection was written and measured slower, so it was not kept ([section](#rewrite-2--native-corner-projection-measured-not-kept)). The divisions in `487988` remain.)*
3. Rewrite 2, stage 4 step 4: suppress run A's draws so the oracle can cover `489434`. The projection needs this as well, because `489158` is reached from the drawing routines. *(Later on 9 December 2026: it did not. The projection loop calls nothing, so a [two-hook comparison](#rewrite-2--native-corner-projection-measured-not-kept) covered it without drawing twice. `489434` does call the drawing callbacks, so its oracle must still compare what reaches the bridge. The user asked for a report before step 4 starts; the [city profile](#city-profile-after-the-transform) estimates it at 0.5–0.9 ms of a profiled 8.24 ms frame.)* *(Later still on 9 December 2026: Rewrite 2 was [closed](#rewrite-2--closed), and step 4 moved to separate work, begun the same evening.)* *(10 December 2026: `489434` was written natively and was exact on random input, but its derived city saving was under the 0.3 ms bar, so the oracle was not built and nothing was kept; [section](#rewrite-2--native-face-processing-measured-not-kept).)*
4. Rewrite 3: the user decides whether a GPU-resident world with different edge pixels may be built as an opt-in option. The survey's numbers size the buffers. *(11 December 2026: the user asked for Rewrite 3 to begin, on `performance-rewrite`. It begins with Phase A of the [GPU-resident geometry plan](GPU-RESIDENT-GEOMETRY.md), which needs no picture decision.)*
5. Find why one effect sprite's phase at demo frame 600 depends on the build ([picture check](#the-picture-check)). A useful first step: dump every guest range at the capture frame from two builds that land on different sides, and find the first differing game variable. Until then, compare pictures of one change with the same player and its off switch, not across builds. *(Later on 9 December 2026: traced to the order of the game's clock reset and the last loading-screen present during the mission load, which varies from run to run ([where the moving sprite comes from](#the-picture-check)). Still open: what orders them. Next, log the sound play-position reads, the guest threads' hand-overs and their timed waits in the last loading frames. If the order cannot be fixed, the benchmark clock could skip presents made during a load, so the first game frame always starts from the same clock.)*
6. Measure the native transform on the T43 when kits resume. The i686 build is where it gains least on the workstation (1.5–2.1 ×).
7. Decide whether the [inline owner copy](#inline-owner-copy) should be used in the i686 build only, where it made every section about 5 % faster. First find why one i686 candidate flight drew different traffic from the middle of `load` on. *(Added later on 9 December 2026. Later still: the x86-64 loss was a [placement effect](#why-i686-gained-and-x86-64-lost); the copy is faster on x86-64 too. Next, a comparison averaged over several placements on x86-64 and i686, which would settle the copy for both architectures.)* *(Done later on 9 December 2026: the user put the copy [in the game on i686 only](#rewrite-1--inline-owner-copy-on-i686) and stopped testing the x86-64 question. The drifted i686 flight is still unexplained.)*
8. Measure the i686 inline owner copy on the T43 when kits resume, together with the native transform (item 6). *(Added later on 9 December 2026.)*
9. If the face path is taken up again, the saving is in the bridge, not in `489434`. Give the bridge an entry that takes a face already decoded (vertices, texture and shade) from a native `489434`, so the decoding (1.03 ms) and most of the face's guest reads go away, then revisit the [native face processing](#rewrite-2--native-face-processing-measured-not-kept) candidate on top of it. Both would need the user's go-ahead for flights. *(Added on 10 December 2026.)*
