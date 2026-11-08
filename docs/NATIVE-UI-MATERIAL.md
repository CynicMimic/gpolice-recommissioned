# UI material command slice

`src/render/engine_ui_material.c` projects the ordered original render-state
commands and two cache locations for three already hooked UI callbacks:
`0x49C2D4`, `0x49C778`, and `0x49E480`. It does not submit a draw, choose an
OpenGL blend mode, or infer inherited device state. The existing geometry
decoders determine whether the clipped sprite reaches its draw packet. The
direct quad (`49C2D4`) always reaches that packet for a valid source input.

The original lifted bodies in `generated/recomp_0098.c` and
`generated/recomp_0099.c` write a type-8 state packet before the type-3 quad
packet. The commands here, in source order, are:

| Original condition | Emitted `(state, value)` | Cache change |
| --- | --- | --- |
| `579640 != state-slot+8` | `(1, binding)` | `579640 = binding` |
| `57963C & 2` | `(9, 1)` | clear bit 1 |
| Effective alpha `FF` and bit 3 set | `(5429C8, 0)` | clear bit 3 |
| Effective alpha below `FF` and bit 3 clear | `(5429C8, 1)` | set bit 3 |
| Resource `+6` bit 0, `5796A0 != 0`, bit 3 clear | `(5429C8, 1)` | set bit 3 |
| Resource `+6` bit 0, `5796A0 == 0`, bit 2 clear | `(41, 1)` | set bit 2 |

`5429C8` is a selected original state ID, observed as 27 or 33. In alternate
mode, state 33 is stippled alpha; this decoder retains that event without
translating it to ordinary alpha blending. No state 14 or `579644` command is
written by these three callbacks. Upper and unrelated `57963C` bits remain
untouched. The resource's owning handle (`resource +0`) must not be confused
with its state-slot binding token (`5694D0 + 24*slot +8`).

For `49C2D4` and `49E480`, effective alpha is the supplied byte when
`579604` is nonzero, otherwise `FF`. `49C778` produces vertex alpha `80`
when caller flag bit 0 and `579604` are both set, otherwise `FF`. Its other
orientation/storage flag transformations do not change bit 0. On a clipped
no-draw, `49C778` and `49E480` leave both cache locations untouched and emit
no commands. The event API expects the geometry decoder's `emits_quad` result;
it does not attempt to reimplement those clipping paths.

`tests/native_ui_material_original.py` extracts and hash-checks the three
lifted bodies against `src/render/oem-seams.json`, runs them in a private
memory arena, and compares exact event order, values, `57963C`, `579640`,
and no-draw behavior. The bounded matrix contains 24,576 cases, 37,261
state events and 714 clipped no-draws; optimized and sanitizer runs pass.
`tests/native_ui_material.c` covers input rejection and a representative
four-command transition. This is a material-cache slice only: it does not
establish inherited state, GL pixels, or campaign parity. No hooks were added
as part of this work.
