# Native material translation boundary

## Current integration — 2026-11-02

The resolver is integrated with the native live material owner and every active
primitive family. The implementation below is a historical description of its
first isolated test stage. The old diagnostic stop at `499138` is resolved;
see `NATIVE-RENDERER.md` for current lifecycle and resource ownership.

The original state tracker and resolver retain exact OEM perspective state 4.
The native projected-3D adapter `gp_native_material_draw_projected` then selects
perspective-correct texture interpolation in its resolved GPU material, without
rewriting the logical state. This is an explicit native rendering policy:
original scene descriptors can request affine interpolation even for world
geometry. All three textured 3D families use this adapter; UI, sprites and
ordinary 2D submissions keep `gp_native_material_draw`. Depth, blending, fog,
colour-key and texture ownership retain the same resolver behavior.

The additive keyed-texture correction uses the owned TEX key flag to reject
keyed fragments before fog or depth writes. It does not alter the source RGB
palette or reject genuine blue texels. See `COMBAT-EFFECTS-PERFORMANCE-20261102.md`
and `EDGE-RENDERING-20261102.md` for the full-path pixel tests and current limits.

## Historical initial resolver boundary

`src/render/engine_material_resolve.c` translates a **fully known** original
logical render-state record into the small set of materials supported by the
native OpenGL renderer. It is not connected to a draw hook yet. This leaves the
current diagnostic stop at `499138` visible until every inherited state owner
and the texture-resource mapping have been established.

The original `4941AF..4941DD` and `494856..494880` setup paths select
source/destination factors 5/6 (source alpha / inverse source alpha), with an
additional 2/2 (one / one) path at `494834..49484C`. The native renderer also
supports 5/2 (source alpha / one), which later original material branches can
emit. These numeric factor meanings match Microsoft's
[D3DBLEND enumeration](https://learn.microsoft.com/en-us/windows/win32/direct3d9/d3dblend).
`GP_BLEND_OFF` applies when original alpha blending is disabled; the retained
depth-test and depth-write toggles come from original states 7 and 14. State 41
maps to native keyed texels only when the owned image actually contains the
matching key. Original flat shade 9=1 is accepted only when the caller proves
all vertex colours are uniform; shade 9=2 can interpolate.

The translator rejects unknown inherited fields, unresolved OEM texture
bindings, enabled state-33 stipple, unsupported blend pairs, nonuniform flat
shading, and combined key plus blending. It leaves the output untouched on any
rejection. A caller must separately map the original device token (state 1)
to the stable registered resource handle and verify the image flags; this
function cannot infer the mapping from a token. `tests/native_material_resolve.c`
checks accepted factor/depth cases and these rejection gates in normal and
ASan/UBSan builds. Earlier private GL pixel fixtures cover the corresponding
native blend/depth modes at 0× and 4× MSAA, but do not prove game integration,
historical stipple pixels or the current 2× Mesa request.
