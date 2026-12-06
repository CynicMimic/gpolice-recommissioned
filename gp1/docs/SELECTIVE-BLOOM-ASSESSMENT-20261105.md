# Selective world bloom assessment — 2026-11-05

Historical assessment. The subsequent implementation, defaults, comparison and
validation limits are documented in [SELECTIVE-BLOOM.md](SELECTIVE-BLOOM.md).


Selective bloom is feasible in the current native OpenGL renderer. The proposed
result is a small coloured halo around luminous effects, lights, billboard
images and lit window pixels. Selection must happen at the material/texture
boundary, before the scene becomes a single image. A brightness threshold over
the final frame cannot reliably distinguish a window from a bright wall or HUD.

This is an assessment only. No renderer, binary, settings, saves or assets were
changed, and no build or gameplay test was run. The previous weapon-effects
replacement remains cancelled; this proposal uses the current original effects.

## Source findings

The current [renderer](../src/render/native_render.c) uses OpenGL 3.3 core,
RGB8 scene colour, depth24/stencil8 and explicit blending. Its shader has one
colour output and its framebuffer loader has no multiple-output setup yet.
Framebuffer sRGB conversion is disabled. A selective emission attachment,
classification metadata and blur/composite passes would be new implementation.

[Material resolution](../src/render/engine_material_resolve.c) distinguishes
ordinary alpha, ONE/ONE and SRC_ALPHA/ONE blending. Additive blending is useful
evidence for classification, but is not itself a complete luminous-material
definition. The current [material structure](../src/render/native_render.h)
has no world-emission field.

[Texture registration](../src/render/engine_texture.c) owns decoded TEX/PAL/BMP
images, upload lifetime, palette revisions and texture substitutions. Its
[smoke catalogue (reference)](HISTORICAL-REFERENCES.md#ref-d09e985003a1) demonstrates classification by
decoded image identity. Billboard handling also demonstrates content checks
alongside resource identity. Runtime handles and addresses alone are unsuitable
as persistent identifiers because resources can be reloaded or aliased.

The [effects study](EFFECTS-STUDY-20261105.md) identifies muzzle flashes,
tracers, engine glow, sparks, explosion sequences and diffuse smoke. The
[billboard study](BILLBOARDS-20261103.md) identifies real segmented world meshes
and their animated texture sequences. These provide a starting catalogue, not
exhaustive luminous coverage. This assessment has not enumerated all city-light
or façade/window textures, inspected their pixels, or established a universal
original emissive flag. Window-mask coverage remains the largest content task.

[World effects](../src/render/world_effects.inc) can be deferred until after
opaque receivers and shadows. The existing world-complete callback in
[native_shadow_live.c](../src/render/shadows/native_shadow_live.c) replays them
before switching to cockpit depth layer 2. However, opening that deferred queue
currently depends on enhanced GPU shadows. Bloom must have its own world-phase
ownership and work with shadows off, CPU shadows and GPU shadows.

## Source selection

| Source | Proposed selection and treatment |
| --- | --- |
| Weapon and engine effects | Reviewed image/shape families for muzzle flash, tracer, sparks, exhaust, plasma and fire. Carry original colour, animation, opacity and visibility into emission. Dark late explosion frames lose glow naturally. Smoke and debris have zero emission unless a specifically identified luminous region warrants it. |
| Lights | Identify actual lamp/glow materials; isolate the luminous centre from its housing. Existing large glow sprites and lens flares receive little or no additional broad halo to prevent doubled glow. Nontextured lights need explicit draw/shape classification. |
| Billboards | Catalogue all relevant animation frames and substitutions. Give illuminated artwork a low emission strength, modulated by its actual coloured pixels. Exclude frames, supports and dark pixels. Rotating strips use their real geometry and UVs; the raccoon substitution needs matching metadata. |
| Building windows | Produce a small emission mask aligned with each reviewed façade texture. Only verified illuminated window pixels contribute. Palette-index rules can generate masks where indices are exclusively luminous; otherwise author spatial masks. Inspect palette/animation variants separately. |

Unknown materials default to zero emission. Match decoded content plus descriptor
and draw context where needed: identical artwork can be reused on surfaces with
different meaning. Preserve logical UVs, wrap behaviour and masks through texture
registration, replacement, eviction and handle-generation changes. A diagnostic
emission-only view is essential for spotting glowing wall trim or missing frames.

Use a soft brightness gate only inside selected regions. It can suppress dim
fire edges and black sign pixels, but should not determine scene-wide eligibility.
Emission colour comes from the original texture and tint; red/blue lights should
remain coloured. Apply atmospheric visibility multiplicatively to emission and
do not add the fog colour to it. Otherwise bright haze becomes a glow source.

## Proposed rendering flow

1. While drawing the world, write normal scene colour and a second emission
   image in the same geometry submission. Both use the same raster coverage,
   depth test, colour-key discard and UV interpolation. Add attachment lifecycle,
   draw-buffer setup and shader outputs in the native renderer. Preserve emission
   parameters in queued commands and batching keys.
2. Maintain visibility in that image throughout ordered drawing. Opaque
   nonemitting surfaces write zero emission where they replace the visible
   surface. Ordinary alpha smoke writes zero RGB with its original alpha, which
   attenuates emission behind it. Additive effects add their classified emission
   using the original blend factors. Do not multiply source alpha twice, or
   incorrectly fade ONE/ONE effects by alpha. Original cutout discard still
   rejects keyed backgrounds. Shadow passes must not accidentally clear or darken
   the emission attachment; their draw-buffer state needs explicit isolation.
3. At world completion, after shadows and deferred transparent effects, resolve
   the emission attachment if MSAA is enabled. Filter down to half resolution,
   apply a small separable blur and optionally a much weaker quarter-resolution
   halo. Preserve tiny lights with stable filtered downsampling, rather than
   sampling one pixel from each block.
4. Add the blurred result back to the world target with a low strength and bounded
   contribution. Sampling only the separate blur texture permits an additive
   draw onto the active scene target without reading that target. Restore all
   state before the cockpit and HUD draw. Existing end-frame MSAA/SMAA and
   presentation then proceed normally. Do not wait until gp_render_end to add
   bloom over an already drawn HUD/cockpit.

The second attachment can use the same blend factors as scene colour; independent
per-attachment blend equations are unnecessary for this first design. This keeps
the proposal within the existing OpenGL 3.3 baseline. Khronos describes the
[multiple-output blend model](https://wikis.khronos.org/opengl/Draw_Buffer_Blend).
Driver support, framebuffer completeness and exact requested sample count still
require checks on the allocated format.

This visibility design prevents fully hidden lights from feeding bloom. A small
halo spilling over the silhouette adjacent to a visible light is the intended
optical effect. It does not illuminate nearby geometry or cast light/shadows;
dynamic lighting would be a separate feature.

The optional [smoke optimization](SMOKE-PASS-20261102.md) has its own intermediate
targets. It cannot silently bypass emission attenuation. For a first prototype,
route smoke through the ordinary draw path while bloom is active, or explicitly
extend both its interior composite and edge replay to update emission. Its current
default is off. Validate this interaction rather than assuming ordinary smoke
coverage proves the experimental path.

## Appearance, controls and cost

Begin with a compact halo roughly 2–4 output pixels in radius at a 1080-pixel-high
viewport and a much weaker 8–12-pixel outer halo. Scale from viewport height so
the look stays comparable across resolutions. These are proposed tuning ranges,
not accepted defaults. Billboards/windows should be weaker than flashes; keep
lettering, window spacing and the original effect cores legible. Avoid broad
veiling glow, exposure adaptation, temporal trails or a global contrast change.

Initially retain the renderer's existing colour convention; do not enable global
sRGB conversion or introduce scene-wide tone mapping as part of bloom. A
floating-point emission image avoids premature saturation of overlapping sources,
but does not turn the original RGB8 renderer into a physically calibrated HDR
pipeline. Any future linear-light revision needs its own visual comparisons.

Proposed controls are an enabled switch and a modest strength setting, with
category weights in the catalogue. No settings or hotkey are installed. Keep
prototype enablement explicit until representative comparisons establish an
acceptable default. Disabled mode should allocate no bloom targets and reproduce
the existing image. If optional bloom allocation/shader creation fails, disable
the enhancement with a clear diagnostic and retain the original renderer.

The blur should be inexpensive relative to redrawing the scene, but the extra
attachment adds memory traffic to world rendering. As a conservative example,
RGBA16F at 3200×2000 occupies 51.2 MB per single-sample image, or 102.4 MB at
2× MSAA. The multisample image, full-size resolve and two half-size work images
would total about 179.2 MB before other resources and driver overhead. This is an
allocation estimate, not measured VRAM usage. A packed floating RGB format or
fewer work targets could reduce it after compatibility and quality checks.
Half-resolution blur does not make the full-size emission attachment free.

Measure total GPU frame time and memory on the user's hardware. The earlier
smoke optimization demonstrates why a plausible isolated saving need not improve
complete frames. No frame-rate estimate is justified by this source assessment.

## Implementation order and acceptance

First build the catalogue and emission-only diagnostic for one known effect,
one billboard and one window façade. Review the selected pixels before tuning
blur. Then implement attachment ownership, ordered visibility, the independent
world-complete boundary and the compact blur/composite. Expand texture families
only after those representative cases work.

Focused GPU fixtures should cover opaque occlusion in both submission orders,
keyed ONE/ONE backgrounds, alpha-smoke attenuation, haze fading, unknown-material
exclusion, palette/animation changes and texture-slot reuse. Include tiny distant
lights, screen edges, resizing, 0/2/4 samples and SMAA, shadows off/on and the
optional smoke path. Verify disabled mode against baseline pixels and verify
that the existing HUD glow and cockpit are unaffected by world emission.

Use copied saves and private silent runs for matched bloom-off/on captures of
city windows, rotating billboard faces and combat effects. Frozen camera/time
comparisons help judge subtlety; moving views are necessary for distant-light
shimmer and animated-frame discontinuities. Record complete-frame timings as
well as isolated pass timings. Full-campaign window/light coverage, other GPUs,
Windows and user visual acceptance remain separate checks.

This is moderate renderer work plus a potentially larger content audit. The blur
is straightforward; faithful classification and compositing are the principal
risks. Source references and local document links were checked for this report;
no runtime performance or visual result is claimed.
