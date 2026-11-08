# Native GPU material boundary

The direct OpenGL backend accepts an explicit `gp_render_material` for each
triangle submission. It separates blend mode, depth test, depth write and
cutout. The renderer must be able to express these independently; a single
opaque/blend draw class cannot express every original combination. The existing
draw-class API still maps to its previous GL state for currently integrated
routines. The new API is a boundary for source-backed adapters, not a claim
that all OEM material state has been reconstructed. The active integration now
uses the live material owner and resolver; see
[NATIVE-MATERIAL-RESOLVE.md](NATIVE-MATERIAL-RESOLVE.md) and
[NATIVE-RENDERER.md](NATIVE-RENDERER.md).

`GP_BLEND_OFF` disables blending; `GP_BLEND_ALPHA` uses source alpha and
one-minus-source-alpha; `GP_BLEND_ALPHA_ONE` uses source alpha and one;
`GP_BLEND_ONE_ONE` uses one and one, including when source alpha is zero.
`depth_test` and `depth_write` are independent booleans. Cutout discards source
texels whose alpha is below 0.5, before tint/fog and depth writes. It can coexist
with blending. Keyed ONE/ONE additive sprites require the discard because ONE/ONE
ignores texel alpha and would otherwise reveal their keyed background. See the
[combat-effects correction](COMBAT-EFFECTS-PERFORMANCE-20261102.md).
Invalid combinations, unmapped texture handles, non-finite vertices and
out-of-range depth are rejected before a draw. The engine adapter must resolve
inherited original render state before constructing the material or stop at an
explicit unsupported boundary. The GPU backend does not guess inherited state.

The investigated OEM texture bit `0x800` reaches render state 33, which the
[legacy Direct3D capability documentation](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/d3dcaps/ns-d3dcaps-_d3dprimcaps)
identifies as stippled alpha transparency. That documentation does not define
the exact pattern produced by the original 1997 device. Stipple-enabled draws
remain unsupported until their pixel behavior has a source or device oracle.

The original isolated `tests/native_render_material_pixels.c` check verified
full-source ONE/ONE addition,
depth-writing and non-writing blended draws, ordinary alpha compositing and
invalid-state rejection on a private Mesa core-profile display. Optimized and
fail-fast ASan/UBSan runs passed at 0 and 4 samples. Exact 2× is explicitly
unsupported by this software GL driver. See
`local/stage3/native-material-pixels15/results.json`. These are synthetic pixel
checks; they do not establish OEM material parity, hardware GPU behavior or
campaign acceptance. At that checkpoint, the launcher used the reference
renderer. The ordinary launcher now selects native OpenGL; current state and
the latest evidence are linked from [NATIVE-BASELINE.md](NATIVE-BASELINE.md).
