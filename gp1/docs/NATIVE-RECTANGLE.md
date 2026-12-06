# Native original rectangle primitive

`src/render/engine_rect.c` implements original `49FD04` as direct untextured
native triangles. It consumes the original scalar rectangle arguments, source
viewport and two original behavior flags. It never reads a legacy prepared
vertex array, command buffer, graphics object or renderer cache.

This is the primitive reached by the normal frontend boot in
`local/stage3/native-session-boot5/run.log`: x/y zero and width/height 640×480,
through the original `46C2C8` rectangle wrapper. The source is reconstructed
from the hash-pinned original body, retained in `generated/recomp_0100.c` and
the local inspection copy `local/stage3/49fd04-body.c`.

| Identity | SHA-256 |
|---|---|
| Original OEM executable | `7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25` |
| Original `49FD04` lifted body, before native integration | `c7c54801b72e4577b3968bf46ae5eff7b866b0629c797e3e197a59b48e4aeadd` |

## Preserved behavior

The input registers are EAX=x, EDX=y, EBX=width and ECX=height. Four stack words
following the return address contain red, green, blue and opacity. RGB is six
bits per channel here; the original `46C2C8` wrapper reduces its caller's RGB8
channels before calling this entry. The decoder expands RGB6 by multiplication
by four, retaining a maximum channel value of 252. It preserves alpha8.

The source viewport is reached through `[53E0B8]+12`. Its signed 32-bit origin
is at offsets 8 and 12, and dimensions at offsets 24 and 28. The original first
trims negative x/y by reducing width/height, then clips the right and bottom
against **viewport dimension plus one**. Only then does it discard nonpositive
width or height. A nonzero `57969C` adds one to each remaining dimension before
the final far endpoints are reduced by one. Therefore, after clipping:

| `57969C` | Far endpoint relative to the starting coordinate |
|---|---|
| zero | width−1, height−1 |
| nonzero | width, height |

This distinction is retained even for one-pixel dimensions: the zero case
emits degenerate geometry, while the nonzero case emits a one-pixel rectangle.
The native implementation does not normalize these widths, force the flag,
apply a half-pixel shift, or add another clipping rule. Viewport origin is added
after clipping. Arithmetic is explicitly unsigned 32-bit with signed
comparisons, preserving the source's wrapping behavior without signed C
overflow. Conversion to float matches the original integer-to-float geometry
in the isolated oracle, including extreme inputs.

Four vertices have depth 1, reciprocal W 1, zero UVs and the same color. Their
order is top-left, top-right, bottom-right, bottom-left, with triangles
`0,1,2` and `0,2,3`.

The original packs raw opacity into vertices before processing the global
alpha-enable value at `579604`. Its resulting blend state is enabled exactly
when that global is nonzero and opacity differs from 255. The pure decoder
returns both the raw vertex opacity and this decision. The native adapter uses
the UI draw class and forces submitted opacity to 255 when original blending
was disabled. An original zero-opacity rectangle with alpha disabled therefore
remains visible; an enabled zero-opacity rectangle is transparent.

The decoder rejects unsupported viewport dimensions outside 1–16384, RGB
channels above 63 and opacity above 255. Output is unchanged on failure.
An empty rectangle returns success with zero vertices and indices, before
color validation, preserving the original early return. The adapter validates
the stack and original surface/viewport pointers through the checked engine
reader. An active native frame fails explicitly on missing or invalid data;
there is no legacy drawing fallback.

## Integration contract

Add `src/render/engine_rect.c` to the native-render library and include
`engine_rect.h` in the renderer integrator's generated headers. Retain the
existing native frame precondition and replace the unsupported-primitive guard
with:

```c
if (gp_native_rectangle_entry(eax, edx, ebx, ecx, esp)) {
    esp += 20;
    return;
}
```

The original uses `RET 16`; cleanup is 20 bytes including the return address.
The adapter returns zero only when no native frame owns the call. It leaves
the lifted register globals untouched, preserving callee-saved ESI/EDI/EBP.
No original packet allocation, state-cache mutation or packet flush is needed
by the native path. The sole renderer integrator remains responsible for
checking the original function hash and installing the hook.

## Validation

- `tests/native_render_rect_original.py` executes the exact hash-pinned original
  function in a private arena and compares 65,536 cases: 49,999 emitted and
  15,537 empty. It checks vertices, color, depth, reciprocal W, UVs, triangle
  indices, alpha-enable state, stack cleanup and callee-saved registers.
  Cases include both endpoint flags, all source state-cache branch combinations,
  clipping/degenerate boundaries, randomized rectangles and full 32-bit words.
  Normal and ASan/UBSan runs pass. Only this test inspects original prepared
  geometry and commands; the native implementation never does.
- `tests/native_render_rect.c` checks explicit coordinates, negative/right/bottom
  clipping, one-pixel/empty geometry, wrapped arithmetic, input rejection and
  atomic failure. Its adapter fixture permits only the twelve named scalar
  reads, checks direct UI submission and verifies alpha-disable behavior.
  Optimized and ASan/UBSan runs pass with warnings treated as errors.
- `tests/native_render_rect_pixels.c` uses the real native OpenGL renderer and
  compares every channel of its 160×120 output against independently specified
  rectangles, allowing one quantization unit. Both endpoint modes, degeneracy,
  empty geometry, original viewport origin/clipping, RGB6 expansion, partial
  opacity and disabled alpha pass at 0 and 4 samples in optimized and sanitized
  builds. Exact 2-sample allocation is explicitly unsupported by this Mesa
  driver. The owned private Xvfb display was cleaned up; no game, audio, user
  display or user save was used.

Oracle evidence is in `local/stage3/rectangle-original.json` and
`rectangle-original-sanitized.json`; pixel results are in
`local/native-rectangle-pixels/results.json`. LeakSanitizer is disabled for the
sandbox's traced process environment. These establish this primitive's source
semantics and direct native pixel output. They do not establish full frontend,
mission or physical GPU acceptance, nor legacy-driver pixel equivalence.

Unit target sources are `tests/native_render_rect.c` and
`src/render/engine_rect.c`, with include path `src/render`. The pixel target
uses `tests/native_render_rect_pixels.c`, `src/render/engine_rect.c` and
`src/render/native_render.c`, linking SDL2 and libm. The oracle uses the local
Python environment with `pefile`, the supplied original executable, and the
generated source; it accepts `--sanitize` and `--report`.

For a possible Windows port, this module needs only the same native renderer
and checked engine reader. Its fixed-width arithmetic, stack contract and
endpoint flag must remain unchanged. No COM surface, execute-buffer conversion
or platform-specific graphics interception is part of the module.
