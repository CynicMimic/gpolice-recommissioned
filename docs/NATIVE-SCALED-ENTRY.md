# Live native scaled-image callback adapter

`engine_scaled_entry.c` joins the independently verified `49D0B4`/`49DA44`
geometry decoder, ordered material decoder, native registration owner and
native material owner. The adapter is deliberately thin: it reads the
original callback ABI and viewport, resolves the handle-cell to its active
native image and logical slot token, applies the exact ordered state events,
commits the cache mirror, then draws the decoded quad. A fully clipped quad
returns without a state packet, cache commit or draw.

Both callbacks receive the TEX handle-cell address in EAX, source X/Y in
EDX/EBX, and source width in ECX. ESP points to the return address. Stack
`+4,+8,+12,+16,+20,+24` supply source height, destination X/Y/W/H and
orientation. `49DA44` additionally reads packed endpoint colour words at
`+32/+36`; `+28` is unused by its body. The lifted hooks must consume 28
bytes total for `49D0B4` (`ret 0x18`) and 40 bytes for `49DA44`
(`ret 0x24`). These ABIs are supported by the original-body fixtures and
the OEM source sites cited in `NATIVE-QUAD-FAMILY.md`.

The adapter obtains the live GL image through
`gp_native_session_texture(handle,...)`, and separately obtains the logical
state-1 token through `gp_native_session_texture_link(handle,0,...)`. The
token is used only for material-state transitions; the GL name is used only
for the native draw. Resource flag byte `+6`, OEM opacity switch `579604`,
alpha capability `5796A0`, and OEM-selected alpha state ID flow into
`gp_engine_scaled_material_events`. When blending is disabled, submitted
vertex alpha is forced to 255, matching the original fixed-function opaque
effect. The native renderer uses the decoder's physical-image UVs and
transposed-image orientation transform, without legacy atlas placement.

`tests/native_scaled_entry.c` stubs the live owners around the real geometry
and material decoders. Optimized and ASan/UBSan runs pass callback argument
reading, ordered token/shade/alpha events, clipped no-draw cache preservation,
and `49DA44` gradient submission. The underlying hash-pinned OEM oracles
remain `tests/native_quad_family_scaled_original.py` and
`tests/native_scaled_material_original.py`; this adapter test does not claim
whole-game behavior. Both entries are active in the native session through the
root integrator. Native OpenGL is now the ordinary launcher selection; see
[NATIVE-RENDERER.md](NATIVE-RENDERER.md) for the complete current path.

The first isolated-audio flight probe reached a valid HUD `49D0B4` call with
TEX `128×128`, source `(0,0,127,0)` and destination `(98,256,127,0)`.
Original `49D15A..49D16A` exits before material or geometry when the
destination height is zero. The native geometry decoder now returns an empty
face for that bounded nonnegative zero-extent case; `49DA44` has the same
early exit at `49DB56..49DB66`. The hash-pinned original oracle includes
zero-height cases and passes 4,096 cases per entry in optimized and
ASan/UBSan builds after removing only the injected live hook from the lifted
body. The subsequent private Xvfb copied-save flight probe ran to normal
window-close at 47 seconds, including the formerly failing HUD path. Its
evidence is `local/stage3/native-session-flight-accept-02`.
