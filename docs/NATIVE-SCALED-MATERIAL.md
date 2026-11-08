# Scaled-image material packet and cache projection

The two OEM scaled-image callbacks, `49D0B4` and `49DA44`, each write an
ordered type-8 render-state packet before a quad packet when their clipped
geometry is visible. `src/render/engine_scaled_material.c` projects that
packet and the original `57963C` state word and `579640` texture-binding
cache. It does not select an OpenGL material or submit geometry. The resource
handle in EAX is distinct from the state-table binding token at slot `+8`.

| Source condition, in packet order | Event | Cache change |
| --- | --- | --- |
| `579640` differs from slot `+8` | `(1, binding)` | replace `579640` |
| `49D0B4`: bit 1 set | `(9, 1)` | clear bit 1 |
| `49DA44`: bit 1 clear | `(9, 2)` | set bit 1 |
| Effective alpha `FF`, bit 3 set | `(5429C8, 0)` | clear bit 3 |
| Effective alpha `80`, bit 3 clear | `(5429C8, 1)` | set bit 3 |
| Resource `+6` bit 0, `5796A0 != 0`, bit 3 clear | `(5429C8, 1)` | set bit 3 |
| Resource `+6` bit 0, `5796A0 == 0`, bit 2 clear | `(41, 1)` | set bit 2 |

The `49D0B4` shade branch is at `49D4FF..49D52A`; `49DA44` has the
opposite branch at `49DF00` and `49E380..49E3A0`. This is a substantive
difference from the already verified UI material decoder: its `49C778`
path clears bit 1 and emits `(9, 1)`, whereas `49DA44` sets bit 1 and
emits `(9, 2)` when it was clear. The `49D0B4` event sequence otherwise
matches that UI path for equivalent inputs, but its vertex alpha is `80`
whenever orientation bit 0 is set, even if general opacity is off. Both
scaled functions use the effective `80` only when `579604` enables general
opacity; otherwise the material decision uses `FF`. `49DA44` writes opaque
gradient vertex colours while still using orientation bit 0 for this state
decision. `5429C8` is preserved as the OEM-selected state ID, 27 or 33;
the decoder does not assume that ID 33 is ordinary alpha blending.

Clipping is resolved by the source-backed quad decoder before material
projection. A fully clipped call emits no packet and leaves both cache
locations unchanged. The corrected bottom-clip source-height calculation
is deterministic and covered by the oracle; it does not create a material
special case. No state ID 14 or blend-factor pair is emitted by either
callback. Other cache bits and inherited device state remain unchanged.

`tests/native_scaled_material_original.py` checks the OEM executable SHA-256
and both generated body hashes, runs the original functions in a private
guest-memory arena, then compares each event in order and both complete
cache words with the pure decoder. It passed **8,192 cases**, **8,917
ordered events**, **3,000 clipped no-draws**, and **3,358 bottom-clipped
inputs** in optimized and ASan/UBSan runs. Evidence is in
`local/stage3/scaled-material-original.json` and
`scaled-material-original-asan.json`. The generated code's negative signed
shift is excluded from UBSan, and LeakSanitizer cannot run under this tool
environment's ptrace. `tests/native_scaled_material.c` passes optimized
and sanitized and checks the opposite shade branch, cache preservation,
and invalid-input behavior. No bridge, hook, CMake target, manifest entry,
game launch, or hardware GPU claim is part of this slice.
