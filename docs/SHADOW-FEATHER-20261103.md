# GPU edge feather and 70% opacity — 2026-11-03

**Historical six-pixel checkpoint:** the later [custom-width update](SHADOW-WIDTHS-20261103.md)
adds INI-selected widths from 0 to 512. The measurements, hashes and absence of
an INI width control below describe this earlier build and remain unchanged.

Vehicle shadows now have a narrow, slightly softened outline, processed on the
GPU at full drawable resolution. The final requested appearance uses a
six-pixel inward feather and approximately **70% interior opacity**, for both
hard and soft shadows. Projection remains straight down. Vehicle selection,
offscreen eligibility, draw distance, receiver ownership and exact depth replay
retain their existing rules. [SHADOWS.md](SHADOWS.md) is the current detailed
implementation guide; [the evidence record (reference)](HISTORICAL-REFERENCES.md#ref-505856a3e350)
collects build identities, checks, settings and results.

## Implementation and appearance

The existing stencil coverage is still a hard per-sample geometric decision.
Softening does not rerun CPU silhouette calculations or shift shadow volumes.
Instead, `native_shadow_stencil.inc` builds a reusable R8 colour mask of that
coverage, sharing the scene's depth/stencil attachment. It resolves the mask at
the same resolution when MSAA is enabled. A fragment shader filters the mask
while replaying the original receiving surface at exact depth.

The filter is a thirteen-by-thirteen Gaussian kernel with a two-pixel standard
deviation. Forty-nine bilinear fetches compute its 169 weighted samples,
reaching six physical pixels per axis. It stays in the existing composite pass
and shades only depth/stencil-approved fragments, avoiding another full-rectangle
blur pass and intermediate image. Fully covered
interiors retain exactly the configured opacity. Final stencil and receiver
depth tests restrict blending to originally eligible samples: feathering goes
inward instead of spreading a halo over the ship, another owner or foreground
geometry. Source-triangle seams are filtered as part of one union and do not
become artificial feather edges. Thin features with no full-width interior can
be lighter throughout. This is a narrow screen-space edge treatment, not a
physical penumbra that grows with caster height.

Flat receiving planes write the mask in the same draw that establishes stencil
coverage. Slopes and stacked receivers need one additional stencil-tested mask
draw after volume/occlusion processing. Mask storage is reused for all vehicles;
clears and resolves use the current scissor region, and sampling excludes stale
pixels outside it. There is no gameplay pixel readback or CPU image filtering.
At 3200×2000 with 2× MSAA, nominal additional R8 storage is 19.2 MB (18.31 MiB),
plus driver layout overhead. No extra depth buffer is allocated.

`[Shadows] Opacity = 179` is the nearest integer to 70% on the existing 0–255
scale: 70.196%. The live INI, template and parser fallback now use that value.
It is shared by feathered GPU shadows, hard GPU shadows and the CPU reference
path. Approximately 30% of the original surface colour remains at the centre
of one shadow; overlapping casters can darken further. Only this requested
value changed in the live configuration; saves and other choices were preserved.

F4 still toggles all enhanced shadows for the session. `GP_SHADOW_FEATHER=0`
selects hard GPU edges for diagnosis, skipping mask allocation, resolve and
filtering; unset or `1` enables the feather. Other values fail initialization.
It is read at the first shadow initialization per GL context and is not persisted.
There is no separate user-facing mask-resolution or feather-width setting.
Stencil follows game resolution/AA; the softening mask is also full resolution.

## Validation

The final normal build and private candidate are byte-identical:

`39dea15322c23f15458ddb2fc6ced764cbe82033c01808dc2358ed396d84d2c9`

The final full suite passes **104/104 CTests**. The actual GPU fixture passes
hard and feathered modes at **0, 2 and 4 samples** on Mesa 26.0.8, Intel Iris Xe
(RPL-P), OpenGL 4.6 core. It checks centre opacity, edge width, internal seams,
duplicate/mixed-winding source faces, higher blockers, owner exclusion, small
vehicle receivers, camera-inside volumes, below-surface views, distant slopes,
multiple casters sharing mask storage and UI rendering after shadows.

At 2× MSAA, the 120-grey rectangle fixture has centre value **36** in both hard
and soft modes. The soft edge's rows 154–160 are **42, 49, 62, 99, 120, 120, 120**.
The hard/soft image comparison changes 1,850 pixels with AA off and 1,864 pixels
at 2× and 4× MSAA. It changes no interior pixel in the checked core, no pixel
outside hard coverage and no pixel to a darker value. These checks establish
the bounded effect; they are not user acceptance of every gameplay view.

Private final gameplay evidence and cleanup are recorded in the evidence JSON.
The test uses copied saves/settings, a private headless display and hardware-free
silent audio. It checks 3200×2000 gameplay at exact 2× MSAA, with F4 off/on.
The user's live game is never controlled. See the evidence record for the
outcome and capture paths; visual acceptance remains the user's check. Captures
at 36/39/42 seconds show shadows on/off/on, and the run logged no shadow build
failure, receiver overflow or OpenGL error. Traffic changes between captures,
so these are not golden-image opacity comparisons.

The final six-pixel run completed owned cleanup with compositor exit 0, no native
child remaining, all owned audio groups removed and the private runtime deleted.
An earlier three-pixel candidate's compositor reported `corrupted double-linked
list` during termination after successful captures. That failure remains in
`game-opacity70` and the development evidence; its cause was not established and
the final successful shutdown is not claimed as a specific fix for it. The
existing music-load failure count is unrelated to shadows.

## Measured cost

`shadow-gpu-benchmark` compares hard versus feathered GPU paths at 1280×960,
2× MSAA, opacity 179, 36 casters and 10,000 receiving triangles. Each scenario
alternates hard/soft twice, excludes ten warmup frames and measures 90 frames
per run. CPU submission includes receiver capture/selection and driver calls.
Completion additionally waits for GPU work, including the normal colour resolve
and a one-pixel readback. Original ground drawing finishes before timing;
display presentation is excluded. These are not whole-game FPS measurements.

| Scenario | Hard CPU submission | Soft CPU submission | Hard complete | Soft complete | Added complete cost |
| --- | ---: | ---: | ---: | ---: | ---: |
| Cached flat roads | 0.989 ms | 1.109 ms | 2.068 ms | 3.694 ms | 1.626 ms |
| Changing vehicles on slopes | 1.446 ms | 1.725 ms | 4.248 ms | 6.849 ms | 2.602 ms |

CPU submission increased by about 0.12 ms on flat roads and 0.28 ms on slopes,
including any driver backpressure. No pixel filtering was moved to the CPU. Extra GPU work and
bandwidth are measurable: soft shadows are not free. Complete times varied
between 1.910–2.227 ms hard / 3.550–3.839 ms soft on flat roads and
3.922–4.573 ms hard / 6.635–7.063 ms soft on slopes. Different output resolutions,
receiver complexity and screen coverage can change the cost substantially.

Benchmark images count pixels below 50 for the new opacity and record that
threshold explicitly. Earlier opacity-250 results used a threshold of 10, so
their dark-pixel counts must not be compared directly. The earlier hard-shadow
[GPU report](SHADOW-GPU-20261102.md) remains historical evidence.

### Interpreting the reported performance improvement

After trying the six-pixel revision, the user reported that performance seemed
better. A read-only review of the recorded measurements on 2026-11-03 does not
establish that widening the feather caused a speedup. The previous three-pixel
and final six-pixel soft paths completed the flat workload in 3.802 and 3.694 ms,
respectively; the sloped workload took 6.730 and 6.849 ms. These small, opposite
changes are within the observed run-to-run spread. The flat hard control also
changed from 2.399 to 2.068 ms between those sessions, although it skips the
feather entirely. The source records are
`local/shadow-feather-20261103/benchmark-summary.json` and
`local/shadow-feather-20261103/benchmark-feather6-summary.json`.

Both checkpoints already used 70% opacity and the combined flat stencil/mask
draw. Neither change can explain a gain specifically from three to six pixels.
The wider filter performs more texture fetches; lowering nonzero opacity does
not remove geometry or passes. Against the hard path in the final benchmark,
softening adds the 1.626–2.602 ms shown above. The earlier move from CPU shadow
geometry to GPU stencil did substantially reduce the measured shadow workload,
but predates this feather-width change.

Differences in traffic, camera position, sloped receivers and shadow screen
coverage are plausible explanations for a gameplay gain. CPU or presentation
limits can also hide added GPU work; system load, warm caches and clock changes
are other possibilities. These are hypotheses, not an identified cause in the
user's session. The private gameplay logs contain mixed interval changes with
different workloads and do not provide a matched whole-game comparison. No new
runtime test was run for this review. Attribution would require matched scene,
camera, settings and warmed runs, comparing frame time as well as shadow time.

## Development checkpoints and recovery

The first candidate used a two-pixel kernel and retained opacity 250. Its GPU
fixtures and private gameplay are retained under `local/shadow-feather-20261103/`
as development evidence. A later request changed both modes to 70% and widened the edge to three
pixels; the final request selected six pixels. The `opacity70` directories
preserve that intermediate three-pixel build. Final evidence is in
`gpu-feather6`, `bench-feather6-*`, `game-feather6` and `candidate-feather6`. The initial mask path
replayed receivers into the mask; the optimized path fuses flat coverage and
copies the completed stencil union for volumes. The final guide documents only
that implementation. No previous acceptance record was rewritten.

For a hard comparison, restart with `GP_SHADOW_FEATHER=0`; it keeps opacity 179
and all current gameplay settings. The prechange binary, INI and source snapshots
are under `local/shadow-feather-20261103/baseline/`. Restore only intentionally
selected files with the game closed; do not overwrite later user settings or
other workspace changes. The repository contains unrelated work from other
features, preserved throughout this change.

Unsubmitted/back-facing roofs and keyed cutouts remain outside the collected
receiver model. Exactly vertical walls have zero area under downward projection.
Every supplied viewpoint, full campaign, custom vehicle sources, live window
resizing, other drivers and Windows remain outside this bounded validation.
The full-resolution resolve/shared-attachment rules follow the Khronos
[framebuffer documentation](https://wikis.khronos.org/opengl/Framebuffer) and
[multisampling description](https://wikis.khronos.org/opengl/Multisample).
