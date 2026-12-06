# Depth-write ownership at the `499138` diagnostic stop

**Historical investigation status — clarified 2026-11-02.** The early no-go decision below records an unresolved OEM depth-state investigation, not a current stop on native rendering. The active renderer supplies explicit world/cockpit depth policy; see [NATIVE-RENDERER.md](NATIVE-RENDERER.md) and [SHADOWS.md](SHADOWS.md). The body below retains the original evidence and scope.

The v1.19.2 OEM lift is pinned to executable SHA-256
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.
This audit makes **no-go** the decision for a native `499138` material hook:
the effective original value of Direct3D render state 14
(`D3DRENDERSTATE_ZWRITEENABLE`) at that draw is not established. There was no
game launch or native renderer change for this audit.

## What the OEM actually initializes

`generated/recomp_0092.c`, original `494068`, starts by checking `5429D8`
and uses the DirectDraw/Direct3D COM objects at `588008`, `58800C`, and
`588014` (`49408A..4940AE`, `49444F..4944B7`, `494635..494658`). It also
chooses engine render-state *IDs and values*, not device state 14:

| OEM instruction | State effect |
| --- | --- |
| `4941C5..4941E3` | `5429B8/BC/C0/C4/C8/CC = 5/6/5/6/27/2` |
| `49486A..494886` | alternative mode sets `5429B8/BC/C0/C4/C8 = 5/6/5/6/33`, plus `5795B8=1` |
| `49483E..49484C` | another capability path changes `5429B8/BC` to `2/2` and sets a bit in `5795B8` |

The alternative is reached from the configuration test at `494226..494234`;
the `2/2` override is reached from the capability test at
`494207..494220`. Accordingly, a native initializer may reproduce these
values only after assigning a source-backed native meaning to those
configuration/capability inputs. It must preserve the branch distinction:
hard-coding `5429C8=27` or always using blend `5/6` would contradict OEM
paths. At minimum, the logical fields `5429B8..5429CC` and matching mode
flags need initialization before a decoder consumes them.

The current `src/render/native_session.c` replaces the entire `494068`
body (`gp_native_session_entry` case `0x494068`). Its `initialize()` copies
the logical defaults from `4942EE..494360`, sets the logical surface size,
and explicitly reports that it creates no DirectDraw/Direct3D objects. It
does **not** write `5429B8..5429C8` or create a device state. Its `4949D4`
hook fabricates a capability shape, which cannot retrospectively select the
skipped `494068` branches. Thus even the OEM *mode* globals are unowned in
the native session. This is independent of the depth-write gap.

## Render-state 14 is not in the identified OEM packets

The initial `D3DOP_STATERENDER` packet built at `4A09D0` in
`generated/recomp_0101.c` begins with its instruction header at
`4A09DB..4A09E5`. Its state records start with 8, 9, 7, 29, 22, 4 and
continue with 26, 21, 33, 41, 19, 20 and other states according to
branches. The `0x14` literal at `4A0B3D` is hexadecimal **20**
(`DESTBLEND`), not decimal 14. The same function resets engine caches
`57963C` and `579640` at `4A0A30..4A0A45`; those caches contain no proven
depth-write value.

`499138` in `generated/recomp_0096.c` issues its own state-1 texture
token, state 9, selected 27/33 and sometimes 41 at `4993AE..49959C`.
It does not issue state 14. The already audited `494A18`, `49C778`,
`4A6900`, `496530` and `497368` OEM paths in
`docs/NATIVE-TEXTURED-OWNERS.md` do not establish state 14 either. A scan of
literal packet record writes in the generated corpus found no direct
`(14, value)` record; this is bounded static evidence, **not** proof that
no indirect COM call, table-fed packet, or earlier device operation could
change state 14. The observed recent-call ring is likewise not a complete
ordered state trace.

## Why a default of one is not OEM evidence

A contemporaneous [Microsoft DirectX 5 SDK render-state reference, preserved
in a documentation mirror](https://library.thedatadungeon.com/directx5/html/dire2gah.content.htm)
states that `D3DRENDERSTATE_ZWRITEENABLE` defaults to TRUE. That is a useful
primary contract for a DirectX 5 device. It does not by itself identify the
OEM's actual device interface and creation path, establish that the selected
HAL retained that default, or rule out an indirect change before `499138`.
The native session creates no such device. This remains a conditional lead,
not clearance to seed the native material tracker.

`third_party/pcrecomp/runtime/win32hle/d3d.c:1..12` describes its own
DirectX 6 `IDirect3D3`/`IDirect3DDevice3` software implementation for a
1999-game HAL. Its `dev_reset` sets `rs[14]=1` at line 163; `d3_CreateDevice`
calls that reset at lines 181–195. The separate `third_party/recomp-kit/dx`
implementation also seeds state 14 to one (`d3d.cpp:2174`). These are
emulator implementation choices, not observations from the OEM executable,
and neither proves the initial value of the *effective OEM Direct3D HAL
device* and capability path. Later Direct3D9 defaults have the same scope
problem. A contemporaneous primary contract for this exact device and
creation path, or a measurement at that boundary, remains necessary.

The OEM's `494650` call through `[vtable+0x58]` uses the object loaded from
`588014`, but its arguments are a structure at the stack and the object
pointer, not `(state=14, value)`. Its mere vtable offset cannot be read as a
state-14 setter without identifying the interface and arguments. In
particular, the observed source does not justify attributing an indirect
state-14 command to this site.

The native `engine_material_resolve.c` correctly requires
`GP_MS_Z_WRITE` in its known-state mask. Seeding it from the local HLE
default, `57963C`, an OpenGL default, or a later Direct3D specification
would fabricate evidence and make `499138` appear resolved when it is not.

## Bounded route to a go decision

1. Separately establish the OEM device interface, chosen HAL/capability
   branch, and state 14 immediately after the original `CreateDevice` and
   initial execute packet, using a contemporaneous Direct3D runtime that can
   answer `GetRenderState(14)` or a contemporaneous primary API contract
   applicable to that exact path. Verify later writers up to the diagnostic
   draw, including indirect device calls. The current native session cannot
   serve as that oracle because it intentionally creates no device.
2. Reproduce the mode-global branch in the native `494068` replacement from
   explicit capability/configuration evidence. Keep this independent of the
   depth-write owner.
3. Seed an explicit logical depth-write owner only from step 1's result,
   then carry ordered material commands from the reached hooks through
   `499138`. Resolve the texture owner and compare bounded pixels before
   enabling the native draw.

A small isolated original-function oracle is not feasible for this question:
`494068` depends on live DirectDraw/Direct3D COM objects and HAL behavior,
while `499138` relies on the inherited device result without reading it. A packet-only oracle can
confirm that no direct state-14 record is emitted, but cannot answer the
effective device state. No `tests/native_depth_owner*` fixture was added
because such a fixture would test the wrong boundary.
