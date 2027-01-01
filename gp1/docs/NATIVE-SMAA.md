# Native SMAA option

**1 January 2027.** SMAA costs about a third less than before, smooths dark edges it used to miss, and no longer touches the HUD. [Edge mask](#edge-mask) · [HUD](#hud-last) · [Threshold](#threshold) · [Checks](#checks) · [Record](DEVELOPMENT.md#source-20270101)

<a id="edge-mask"></a>
## The weight pass runs only on edges

SMAA has three passes. The first finds edges and discards every other pixel. The second works out blending weights. The third blends. The second is the expensive one, and until 1 January 2027 it ran on every pixel although most have no edge.

Now the first pass marks each pixel it keeps in a stencil buffer. The weights are cleared to zero, and the second pass runs only where the mark is set. The reference shader returns zero for a pixel without an edge, so the picture is the same.

- **The buffer** is one `DEPTH24_STENCIL8` renderbuffer at the picture's size, about 8 MB at 1080p and 33 MB at 4K (calculated). Only SMAA's edge and weight targets use it. The world's shadows keep their own.
- **Each frame** clears it with the edge target, so nothing carries over from the frame before.
- **After a resize** it is made again with the targets.
- **If the driver refuses it,** SMAA works out every pixel as before, with the same picture, and logs `[smaa] No stencil buffer for the edge mask at WxH; blending weights are worked out for every pixel`.
- **`GP_SMAA_MASK=0`** in the environment turns it off, to compare or test. The log says so.

The render thread records these calls like any others. Every OpenGL function in `native_smaa.c`'s table must have a recorder in `render_queue_gl.inc`. `glStencilOp` has none on this renderer, so the pass uses `glStencilOpSeparate`. The mask's own error check asks the driver at once (`glGetErrorNow` in `render_queue.inc`), because the fallback needs the answer.

<a id="hud-last"></a>
## The HUD is drawn after SMAA

*The user, 1 January 2027.* SMAA smooths the world and the cockpit. The HUD, its text and the pause menu are then drawn on the smoothed picture and stay sharp. Before, SMAA ran at the end of the frame and softened the HUD's lettering. Weapons of Justice already worked this way.

1. `gp_render_bloom_world_end` marks the end of the world. SMAA now waits.
2. If a cockpit follows, `gp_native_shadow_live_cockpit_begin` and `_finish` tell the renderer through `gp_render_smaa_cockpit`. SMAA runs when the cockpit is finished.
3. In the views without a cockpit, the first thing drawn after the world starts it.
4. If nothing was drawn, or the frame has no world end, it runs when the frame is shown or read back (`frame_finish`). *Until later on 1 January 2027 it ran in `gp_render_end`.* A frame that another replaces unseen [no longer runs it](NATIVE-MSAA.md#unseen), which saves time with SMAA too.

`gp_smaa_apply` draws the smoothed picture into a second colour texture and swaps it with the scene's own. The scene's framebuffer, depth and stencil stay in place, so drawing carries on in it. With MSAA the HUD is still part of the multisampled frame. [MSAA has its own guide](NATIVE-MSAA.md).

<a id="threshold"></a>
## The edge threshold is 0.05

SMAA treats a colour step as an edge above a threshold. Its High preset uses 0.1, which is 26 steps of 255. Both cities are dark, and many roofs, struts and walls differ from the road behind them by less, so their edges stayed jagged. Both games now use 0.05, the threshold of the Ultra preset, from [`shared/smaa_settings.h`](../../shared/smaa_settings.h). The other High settings are unchanged.

Mean squared error, in 8-bit steps, at the pixels 4× MSAA changes. Lower is better. This game is compared with its 4× MSAA picture, the sequel with a 4K picture reduced to 1080p.

| Contrast of the edge | G-Police, 0.1 | 0.05 | Weapons of Justice, 0.1 | 0.05 |
| --- | --- | --- | --- | --- |
| 13 to 26 of 255 | 42.95 | 24.74 | 43.73 | 30.18 |
| 26 to 52 | 58.02 | 53.92 | 62.78 | 51.65 |
| Over 52 | 464.57 | 465.58 | 474.70 | 480.94 |

- **Lower still** gave no useful gain. It would also reach the steps of the pixel light, which are 0.03 to 0.04.
- **Relative thresholds, longer searches and other corner settings** gave no useful gain either.
- **Textures** look as sharp as before in enlarged stills. SMAA works on the picture, so it still softens strong steps inside a texture.

<a id="checks"></a>
## Checks

| Test | What it proves |
| --- | --- |
| `native-smaa-pixels` | The mask gives the same bytes as the full pass over busy and empty frames, odd sizes and resizes. Refused storage, refused targets and a refused picture texture recover. The caller's depth and stencil survive. |
| `native-smaa-renderer` | Through the renderer and its render thread: world and cockpit smoothed, HUD not, with and without bloom. Also gameplay to menus and back. |
| `native-shadow-live` | The cockpit calls reach SMAA in the right order, also without cockpit shadows. |
| `smaa-shader-embed` | The embedded shader matches `shared/smaa`. |

On Windows the first two are `windows-smaa-pixels` and `windows-smaa-renderer` (1 January 2027).

On the GTX 1660 SUPER nothing differs. On Mesa's software renderer 39 values in the first test differ by at most 3 steps, which the test allows there. A separate trial with the stencil buffer attached but no mask in use differed in the same way, so the buffer causes it on that renderer, not the skipped pixels.

To compare in flight, fly the same fixed-step route twice, once with `GP_SMAA_MASK=0`, and compare the stills byte for byte.

## Earlier record

**3 December 2026.** SMAA now works on the modern backend from OpenGL 3.0. Its edge target stores the two directional channels and its weights and final blend retain their original precision. Earlier requirements below apply to their dated builds.

The optional gameplay SMAA path runs the official three-pass SMAA 1x shader in
the native OpenGL backend: colour-edge detection, blend-weight calculation,
then neighbourhood blending. It operates on a resolved, single-sample scene
colour texture. *(Until 1 January 2027 it returned a framebuffer of its own for
presentation; now it swaps the scene's colour texture, [above](#hud-last).)*
Frontend/menu frames continue to use no anti-aliasing. SMAA is distinct from
the user's selected 2× MSAA mode and is never substituted for it.

The source shader and lookup textures in the top-level
[`shared/smaa/`](../../shared/smaa) are copied from
[`iryoku/smaa`](https://github.com/iryoku/smaa) at commit
`71c806a838bdd7d517df19192a20f0c61b3ca29d`. The original MIT licence is
retained as [`shared/smaa/LICENSE.txt`](../../shared/smaa/LICENSE.txt). `SMAA.hlsl` contains its GLSL 3
compatibility path; `AreaTex.h` and `SearchTex.h` supply the original lookup
data. [`shared/smaa_shader.inc`](../../shared/smaa_shader.inc) holds the shader text as one C string
literal, and `src/render/native_smaa.c` includes it as the initialiser of
`gp_smaa_shader_source`, so a native build has no runtime data-file dependency.
Weapons of Justice includes the same literal for its own shader string. From the
checkout root, `python3 shared/embed-smaa.py` regenerates it and
`python3 shared/embed-smaa.py --check` verifies it; CTest runs the check as
`smaa-shader-embed`. The two non-ASCII comment bytes were converted to `?`; all
shader code is unchanged.

*Until 17 December 2026* each game vendored its own byte-identical copy (here
`third_party/smaa/`) and embedded it with its own script (here
`scripts/embed_smaa.py`, writing `src/render/native_smaa_shader.inc`). The
shared copy replaced both; the shader string the player compiles is the same
text, and the players built before and after are byte-identical
([record](DEVELOPMENT.md#shared-folder-20261217), [shared folder](../../shared/README.md)).

`gp_smaa_open`, `gp_smaa_apply`, and `gp_smaa_close` require a current OpenGL
3.3 core context. *(Until 1 January 2027)* `apply` took the resolved RGB8/RGBA8
colour texture and returned an owned output framebuffer. The source texture must
use linear sampling and clamp-to-edge. The module kept and resized three
intermediate textures; the caller must restore its preferred GL state after the
pass. [native_smaa.h](../src/render/native_smaa.h) describes the present call.

`native-smaa-pixels` verifies a hard diagonal through the real three-pass
pipeline. On the hidden Intel Iris Xe host context it changed 125 pixels and
produced 125 intermediate values. `native-smaa-renderer` verifies full native
gameplay → frontend → gameplay presentation and readback: gameplay produced
125 partial edge pixels, frontend produced zero, four frames presented, the
second identical menu frame reused the frontend command cache, and the second
gameplay frame matched the first. The standalone shader test also passed on
llvmpipe.

## Host 2× MSAA capability

A hidden 16×16 SDL OpenGL 3.3 core context on the host's accelerated Mesa Intel
Iris Xe Graphics (RPL-P), Mesa 26.0.8, allocated **exactly 2 samples** for
both RGB8 colour and DEPTH24 renderbuffers; `glGetError()` was `0x0` for each.
The query source and verbatim results are retained at
`local/stage3/msaa-hardware.c`, `local/stage3/msaa-hardware-host.txt`, and
`local/stage3/glxinfo-host.txt`. The private Xvfb llvmpipe device allocated 4
samples when asked for 2, which the renderer correctly rejects. A complete
2× render-target and gameplay-pixel check on the host is still required.
