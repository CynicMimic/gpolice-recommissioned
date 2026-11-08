# Native auxiliary UI primitives

The source module `engine_aux_primitives.c` reconstructs two original OEM
v1.19.2 untextured draws from engine arguments. It submits direct four-vertex,
six-index geometry to the native renderer. It does not read a prepared legacy
vertex or command buffer. The pinned OEM executable SHA-256 is
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.

| Entry | Original input | Geometry and material rule |
|---|---|---|
| `49EFC8` | EAX/EDX/EBX/ECX are pointers to four packed signed16 XY words; stack arguments 1 and 3 supply colour and opacity | Four points with the original viewport origin; the first vertex receives packed colour/alpha, while the other three have zero colour. The original unsigned zero-high qword conversion is retained even when signed XY plus origin wraps. |
| `4A00CC` | EAX/EDX/EBX/ECX are x/y/width/height; stack has six RGB6 components, horizontal flag and alpha8 | Clips to the original viewport, optionally extends end points, converts RGB6 by multiplying by four, and selects horizontal or vertical two-colour interpolation. |

Both use the existing `GP_RENDER_UI` untextured draw. Alpha is enabled only
when original opacity enable is set and the supplied alpha is below 255; the
adapter forces opaque alpha otherwise. `49FA10` remains an explicit unsupported
entry because it inherits texture and material state that these functions do
not reconstruct.

## Integrated hook contract

`engine_aux_primitives.c` is in the native render target and both entries are
registered with the guarded source integrator. The hook call is
`gp_native_aux_primitive_entry(entry,eax,edx,ebx,ecx,esp)` before the original
body. When it returns true, `49EFC8` must advance ESP by **16** bytes (return
address plus original RET12), and `4A00CC` by **36** bytes (return address plus
original RET32). The module calls `gp_native_engine_view()` and its checked
memory reader, `gp_render_draw()`, and `gp_render_error()`; no additional bridge
function or GL import is needed. A false return means no active native view.
Mapped-data and render failures abort rather than falling back to legacy
graphics. The integration manifest, generated sources and CMake wiring include
both entries. Re-running the hash-guarded integrator reports zero files to update.

## Verification

`tests/native_render_aux_original.py` compares the two exact original lifted
function bodies with the source decoder for **131,072** cases: 114,788 emitted,
16,284 empty. It checks XY, colour, depth, UV, triangle indices, clipping,
blend state and register/stack cleanup. Both optimized and fail-fast ASan/UBSan
runs passed. Source body hashes are checked before the oracle changes the
eight original `MEM64(esp)` expressions to `memcpy` reads. Those x86 qword
loads are only four-byte aligned in the generated C stack. The copy retains
the original eight bytes and value; it does not disable the alignment check or
alter runtime generated code. The earlier `local/stage3/aux-original-sanitized.json`
report is superseded because it marked success despite nonfatal UBSan output.
Corrected reports are `local/stage3/aux-original-optimized-final.json` and
`local/stage3/aux-original-sanitized-fixed.json`.

`tests/native_render_aux.c` passes optimized and fail-fast ASan/UBSan. It checks
source decode, viewport clipping, both gradient directions, alpha, packed
point conversion, invalid inputs, and a checked mock-memory adapter draw.
`tests/native_render_aux_pixels.c` passes private Mesa 4.5 core llvmpipe pixel
checks at 0× and 4× samples in both optimized and fail-fast ASan/UBSan builds.
It checks gradient directions, cropped half alpha, and the one-corner quad
colour ramp. The fixture explicitly reports 2× unsupported because this
driver cannot allocate exact 2× samples. The private display was stopped; see
`local/stage3/aux-pixels-final/results.json` and its per-mode logs.

These checks establish source and software-driver pixel behavior for these two
entries. They do not establish an in-game hit, hardware GPU behavior, frontend
ordering, or campaign progression. The normal renderer remains the accepted
launcher while the diagnostic game run stops at textured callback `499138`.
