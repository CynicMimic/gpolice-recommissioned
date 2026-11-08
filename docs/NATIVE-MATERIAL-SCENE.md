# Original `494A18` scene material transition

**Historical investigation status — clarified 2026-11-02.** The incomplete session hook described below was superseded. `native_session.c` now builds scene events and applies them through the material owner. See [NATIVE-RENDERER.md](NATIVE-RENDERER.md) and [NATIVE-MATERIAL-TRACKER.md](NATIVE-MATERIAL-TRACKER.md) for the integrated path. The body below retains the original evidence and scope.

`494A18` is a **native session hook**, not a non-hooked original writer.
`src/render/native_session.c` handles it through `material(eax)` (lines
81–86, dispatch near line 103). That path copies the selected logical
DWORDs and clamps opacity, but skips the original state-command packets and
cache changes. This matters before a later textured draw because
`57963C` and its second byte `57963D` can then be stale. The standalone
`engine_material_scene.c/.h` decoder describes the original behavior; it
is not wired into the session hook here.

The descriptor's low flag byte selects mode (`0x02`), state 17/18 (`0x04`),
state 4 (`0x08`), state 26 (`0x40`), and non-command copies (`0x20`,`0x80`).
The second flag byte selects opacity switch (`0x02`), clamped opacity
(`0x04`), and three further non-command copies (`0x08`,`0x10`,`0x20`).
The source locations are `494A23..494B9F` in `generated/recomp_0092.c`.
The decoder rejects flag bits with no reconstructed semantics.

When `5429DC==1`, the mode flag first emits one two-event packet for states
19 and 20. Mode **4** chooses `5429B8/BC` and sets bit `0x08` of both
`57963D` and `579645`; every other observed mode value chooses
`5429C0/C4` and sets bit `0x04`. Before setting either bit, it clears
`0x0C` in both bytes (`494BF4..494CAE`). The remaining flags emit, in order,
one packet for states 17/18 (values `2,2` if the low payload bit is set,
else `1,1`), then one state-4 packet, then one state-26 packet. Their
cache updates are respectively `57963D` bits `0x03`, `57963C` bit `0x01`,
and `57963C` bit `0x20` (`494A6F..494B5E`, `494CC5..494D22`). If
`5429DC!=1`, the selected payloads are still copied but none of those
packets or cache-bit updates occurs. Opacity above 255 is clamped to 255
at `494A44..494CB6`. No state-14 depth-write command appears in this body.

`tests/native_material_scene_original.py` extracts the original lifted
body, removes only the session-hook early return, and verifies its SHA-256
against `src/render/oem-seams.json`. It calls that body in private memory
with ample command-buffer space and compares every emitted packet, its
ordering, all 13 modeled globals, and the final packet pointer to the
decoder. Optimized and ASan/UBSan runs each passed **16,384** cases,
**16,382** packets, and **24,028** state events. The separate
`tests/native_material_scene.c` unit checks the mode-4 path and confirms
unknown flags fail without mutating output.

The original overflow path at `494BC0..494D42` calls `4A0D08` and
`4A08B8` when command or vertex buffer limits are exceeded. That path
depends on device flush behavior and is explicitly outside this bounded
decoder and oracle. The decoder does not establish the physical device's
inherited state. To integrate safely, the session owner must apply this
ordered event result to the same logical tracker as later draw hooks and
preserve the resulting cache words; device overflow and unknown state
still need explicit boundaries.

## Integration review at the current native session

The verified decoder is **not yet safe to install as a state-changing call**
inside `native_session.material`. `initialize()` in that file substitutes a
native surface and sets `5429DC=0`; `begin()` changes it to 1, but neither
replays the original device setup at `4A09D0` nor establishes its
`57963C/579644` baseline. They also do not initialize the mode-selected
blend inputs `5429B8/BC/C0/C4` used by the mode branch. The current
`material()` copies payload globals and updates the fog colour, but owns
neither a Direct3D packet buffer nor a persistent logical material tracker.
`gp_engine_material_state` currently accepts states 1, 7, 9, 14, 19, 20,
27, 33 and 41; this decoder can additionally emit 17, 18, 4 and 26, so
feeding all events to that tracker would fail without a source-backed
extension.

Writing the decoder's cache result to OEM memory alone would be risky.
Later original callbacks use those cache bits to decide whether to emit
state commands. If the native path updates a bit without applying its
corresponding logical and graphics state, a later callback can skip a
required transition. The mode branch also changes `579645`, which later
textured restore paths compare against current state. Reading uninitialized
blend globals as if they were real state values could select the wrong blend
factors. Conversely, writing original packet bytes to `57968C` has no
Direct3D consumer in this backend and would only create a misleading
buffer side effect.

The smallest safe behavior-changing boundary is a session-owned material
state initialized from the source-backed setup, with explicit validity for
the current/desired cache and every inherited physical field. It must
accept the ordered 494A18 events, account for states 4/17/18/26 or reject
their reached branches, and stay synchronized with every prior hooked
draw that bypasses its original cache writes. Only then can the session
hook atomically mirror validated cache/global results and use them to
resolve later draws. Until that owner exists, the decoder can be used for
side-effect-free diagnostics or tests; the existing payload-copy path is
the current bounded behavior. This review is read-only and includes no
game-session observation after such an integration.
