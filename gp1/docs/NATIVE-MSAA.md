# MSAA option

**1 January 2027.** With 2× or 4× MSAA, the borders between texels and the outlines of cutouts are now as smooth as the edges of polygons. Textures stay as sharp as before. The game also stopped finishing a frame that nobody sees. At 4K that makes SMAA and Off cheaper, and pays for the smoother MSAA. [Texel edges](#texel-edges) · [The unseen frame](#unseen) · [Cost](#cost) · [Checks](#checks) · [Record](DEVELOPMENT.md#source-20270101)

To use it, choose **Options → Graphics Setup → Anti-Aliasing → MSAA 2×** or **MSAA 4×**, or set `[Graphics] AntiAliasing = msaa2` or `msaa4`. There is no new setting. SMAA, the default, and Off draw the same pictures as before.

<a id="texel-edges"></a>
## Smooth texel edges

Both games draw a texture seen close up with flat, sharp texels. MSAA smooths only the edges of polygons, so the edges of those texels kept their full stair-steps: the bars of the dome, lit windows, the cockpit's screens, painted signs. At 1080p those steps were most of what separated MSAA from a perfectly smooth picture.

Now a pixel that a texel border crosses mixes the texels on both sides, by how much of the pixel each one covers. The border is never wider than one pixel. A pixel inside a texel keeps its exact colour.

The shader code is [`shared/texel_edges.h`](../../shared/texel_edges.h), the same in both games.

1. **Find the border.** The texture coordinate, in texels, and its change across a pixel give the distance to the nearest border on each axis, in pixels. Half a pixel or more away, the pixel is done.
2. **Mix.** The texel at the pixel's centre is already read. One border needs one more read, a corner three.
3. **At a polygon's edge**, the share is the part of the covered samples that lies beyond the border. The art beside the polygon's own part of a texture page stays out, and the two triangles of a wall meet without a seam.
4. **At a cutout's outline**, for example a fence or a tree, each sample keeps or drops itself by the texel at its own position.

What it leaves alone:

| Case | Why |
| --- | --- |
| Minified textures | The texture filter smooths them already. The mixing stops at the size where the driver starts to minify. |
| **Bilinear (Original)** | It blends its texels itself. Only cutout outlines become smooth. |
| HUD art and letters | They have their own sampling. |
| Anti-Aliasing off, SMAA, menus | Their shader programs do not contain the code. |
| The legacy renderer | It has no scene shader. MSAA there smooths polygons only, as before. |

**Where it is applied.** [`texel_edges.inc`](../src/render/texel_edges.inc) inserts the code into the scene programs when MSAA is selected, and builds them again when Anti-Aliasing or Texture Filtering changes. `texel_draw_state` sends each draw's mode and texture size in the uniform `texel_state`.

**What keeps it cheap.** Each point was measured at 4K:

- The texture's size comes from the game. Asking for it in the shader cost 0.15 to 0.2 ms.
- The four samples are worked out together, one in each component of a vector. Loops over the samples cost more than the texture reads. An earlier version with loops took 0.3 ms longer for the same look.
- The filter is fixed when the shader is built, so trilinear carries no code for the others.

**What the driver needs.** The full renderer and MSAA itself. Two extensions improve it where present, and each has its own fallback:

| Missing | Result |
| --- | --- |
| `GL_ARB_gpu_shader5` | A pixel at a polygon's edge reads one texel, inside the polygon, instead of a mix of the covered samples. |
| `GL_ARB_sample_shading` | Cutouts keep their hard outline. |
| The shader does not compile | MSAA smooths polygons only, as before. The log says `[native-render] MSAA smooths polygon edges only:` and the driver's reason. |

**`GP_MSAA_TEXELS=0`** in the environment turns it off, to compare or test. The log says so.

**One limit.** A pixel that is fully covered but touches the polygon's edge can still take a share of the art beside it: at most 22 % with 4× MSAA and half with 2×. Before, it could take all of it.

<a id="closeness"></a>
### How close it comes

Each still is compared with the same frame drawn with 8 samples a pixel at every texel, which is what perfect smoothing gives. Mean squared error in 8-bit steps, 1080p, Mission 1, trilinear filtering, flight blur off. Lower is better.

| Still | 4× MSAA before | 4× MSAA now | 2× MSAA before | 2× MSAA now |
| --- | --- | --- | --- | --- |
| City ahead | 30.32 | 2.65 | 31.68 | 4.01 |
| City, dome lattice | 37.56 | 2.99 | 38.79 | 4.24 |
| Ground | 5.61 | 1.03 | 6.65 | 2.30 |
| Sky | 17.68 | 2.52 | 18.97 | 3.83 |
| Turning, first | 13.69 | 2.59 | 15.66 | 4.63 |
| Turning, second | 15.72 | 3.04 | 17.55 | 4.99 |

2× MSAA is now closer to the reference than 4× MSAA was. The other sharp filters gain as much.

A border one pixel wide was chosen because it had the lowest error in every still. Widths of 1.2 and 1.43 pixels were softer and further off.

<a id="unseen"></a>
## The unseen frame

The 1997 engine clears the screen with a call of its own before it draws. In the native renderer that call is a complete frame, which the real one replaces before it is shown. Until now it was also resolved, or run through SMAA, and painted black twice.

- `frame_finish` in [`native_render.c`](../src/render/native_render.c) now does the last steps of a frame, the MSAA resolve or SMAA, when the frame is shown or read back. A frame that another one replaces skips them.
- `clear` in [`native_session.c`](../src/render/native_session.c) no longer paints a black rectangle over a game frame that is already black.
- Menus are finished at once, because their cache and the CRT effect depend on it.

The pictures are the same. The saving is in every anti-aliasing setting on the full renderer.

<a id="cost"></a>
## Cost

Graphics card time for a whole frame in the city, Mission 1 at 4K, GTX 1660 SUPER, Remastered flight blur. Median of three flights, in milliseconds.

| Anti-Aliasing | Before | Now | Change |
| --- | --- | --- | --- |
| Off | 8.19 | 7.84 | −0.35 |
| **SMAA** | 10.20 | 9.21 | −0.99 |
| **MSAA 2×** | 9.49 | 9.62 | +0.14 |
| **MSAA 4×** | 10.22 | 10.19 | −0.03 |

Two changes pull in opposite directions. Not finishing the unseen frame saves time with every setting. The smooth texel edges cost about 0.5 ms with 4× MSAA and 0.6 ms with 2×. Together, 4× MSAA costs what it did before, and 2× slightly more.

At 1080p the frame takes about as long as before on this machine, 5.0 to 5.4 ms with every setting, because the processor sets the pace there. The card still does 0.25 to 0.3 ms less work for the unseen frame.

<a id="checks"></a>
## Checks

| Test | What it proves |
| --- | --- |
| `native-msaa-texels` | Texel borders and cutout outlines are smooth at 2× and 4×. Neighbouring art stays out. Every filter has its own program, made again when the filter changes. Letters keep their bytes. A frame begun over, shown twice or read after showing is right. Off, SMAA and MSAA can follow each other. |
| `native-smaa-renderer` | SMAA still reaches the world and the cockpit and not the HUD, now that it finishes later. |

`native-msaa-texels` is skipped where the driver has neither 2 nor 4 exact samples. Mesa's software renderer has no exact 2, so it tests 4 only. On Windows the test is `windows-msaa-texels`. The old software library used in the virtual machine there has neither, so a graphics card is needed.

```sh
cmake --build build --target native-msaa-texels-test
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy HOME="$(mktemp -d)" build/native-msaa-texels-test
```

**Not checked.** AMD and Intel cards. The positions of the samples inside a pixel are the standard ones, confirmed on the GTX 1660 SUPER. A driver with other positions would only make cutout outlines and polygon edges slightly less even.
