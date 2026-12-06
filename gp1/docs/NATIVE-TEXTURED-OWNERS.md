# What owns the inherited state at `499138`

**Historical investigation status — clarified 2026-11-02.** The ownership questions below record a bounded handoff before integration. Registration, material tracking and primitive dispatch are now integrated; see [NATIVE-REGISTRATION-OWNER.md](NATIVE-REGISTRATION-OWNER.md) and [NATIVE-RENDERER.md](NATIVE-RENDERER.md). The body below retains the original evidence and scope.

This is a read-only source and diagnostic-log handoff for the v1.19.2 OEM
lift pinned by `src/render/oem-seams.json`. No hook, renderer change, or game
run was made here. The existing isolated geometry and material oracles prove
the reached `499138` polygon and its *own* ordered render-state commands;
they do not prove the material inherited before that command packet.

## Texture identity has three different fields

| Field | Original source site | Meaning and native route |
| --- | --- | --- |
| TEX descriptor owner | `4A1D3A` in `generated/recomp_0104.c` writes the address of the resource **handle cell** passed in EAX to 72-byte registration record `5429E0 + 72*index`, offset `+0`. `4A1CF3..4A1D2D` reuses a record by that cell address. The descriptor address is obtained by dereferencing the cell at `4A1CC9`. | Stable owning handle-cell identity; resolve through `gp_engine_texture_find_handle`, whose cache tracks descriptor revision and related PAL/BMP revisions. |
| Texture-state slot index | Upload path `4A3280` saves its EAX index at `4A328A` and uses a 24-byte stride at `4A32DE..4A32EE`; `4A369C..4A36A9` writes that index to the resource record at `+0x44` through `5669E0 + 4*record_index`. The similar path at `4A3EED..4A3EFA` also writes `+0x44`. | Selects a 24-byte record at `5694D0 + 24*slot`. It is not the TEX owner or a native GL texture. |
| Legacy device binding token | `499138` reads state-slot `+8` at `4993AE`, compares it with `579640` at `4993B1`, emits render state `(1, token)` at `4993BF..4993CB`, and updates `579640` at `4993E0` only if changed. | Use only for ordered logical-state parity. Do not pass it to the native resource cache as a handle. |

`4A1CB4` also maps descriptor flags at `+7` bits `0x2/0x4/0x8`
to registration byte `+5` bits `0x10/0x20/0x40` at
`4A1D9F..4A1DB9`. The native registration hook at
`src/render/engine_bridge.c` currently caches the owner but skips the
original record construction and rejects a nonzero registration flag. A
textured adapter must check that the original record and slot are valid
before treating their token as a device-state event, and check that the
owner still has a live native texture lease.

## Depth write is still inherited

The original initialization packet `4A09D0` (`generated/recomp_0101.c`)
emits state 9, state 7, state 33, state 41, selected 27/33, and blend states
19/20 (`4A09FB..4A0B3D`). Its `4A0A3F` write sets the *cache* `579640=0`
without issuing state 1. It does not establish render state 14
(`ZWRITEENABLE`). `499138` emits state 1, 9, the selected 27/33, and possibly
41 (`generated/recomp_0096.c`, `4993AE..49959C`), but not state 14.
Its `0x800` texture-flag branch elsewhere in the textured family emits
state 33, meaning stippled alpha, rather than depth write. The apparent
`0x14` commands in this source are hexadecimal **20** (destination blend),
not decimal 14. A literal direct-write scan of the lifted render packet
families found no `(14, value)` command; that static observation cannot
exclude an indirect device call or pre-existing Direct3D default. Therefore
the original depth-write value for this draw remains unknown. Setting the
native material's `depth_write` to either value would be a guess.

## Earlier writers in the observed diagnostic path

The read-only `local/stage3/native-session-boot19b/run.log` trace records
`494A18` via `459778`, then `49C778` and `4A6900`, several `496530` and one
`497368` draws, then `499138` via `489434`. The crash occurred at the
explicit unsupported `499138` entry. This is a recent-call ring, not a full
ordered state log; branch choices and state values cannot be recovered from
it. The same `499138` stop appears in boot14.

`494A18` is a native **session hook**. Its original body can set low cache bits at
`494B11/494B5E`, blend-mode cache byte `57963D` at
`494A9E/494AC6/494C19/494C3F/494C7A`, and the desired-mode byte
`579645` at `494C28/494C46/494C81`. It emits states 19 and 20 at
`494C13/494C55`; the latter source literal is `0x14` (20). Its presence
in the recent-call ring does not prove which branches ran. The current
`native_session.c` replacement copies the logical material globals but skips
these original cache and command effects; it has no Direct3D device.

The hooked `49C778`, `4A6900`, `496530`, and `497368` bodies also write
`57963C` and/or `579640` in the OEM source, but their native hook paths skip
those writes. In particular, `4A6900` emits state 1 and updates `579640`
at `4A6BED..4A6C04` in the original; the six polygon-variant state tails
are covered by `engine_material_state.c` but not applied by the bridge.
`49C778` has a differential-tested event model in `engine_ui_material.c`,
also not applied by the bridge. Thus reading `57963C/579640` just before a
new `499138` hook can see stale cache values because the native `494A18`
replacement and the primitive hooks omit their original state writes. `494A18` itself
also shows why the initial desired blend word `579644` cannot be treated as
immutable for the whole diagnostic session.

## Smallest safe integration route

1. Keep the `499138` hook unsupported while inherited fields are unknown.
   Capture or reconstruct the original render state 14 at device setup and
   any later writer, with a private source-backed or device-state oracle.
   Track validity independently from the `57963C` cache, since that cache
   has no depth-write bit established here.
2. Make one session-owned logical material owner apply ordered events for
   every *reached* active hooked primitive before `499138`, including
   `49C778`, `4A6900`, `496530`, and `497368`. Add the source-backed
   transitions omitted by the native session's `494A18` hook. Do not seed the
   tracker from stale OEM cache
   after hooks have run. Compare a mixed sequence with the original command
   packets, not just isolated primitive calls.
3. At the new draw, use the decoded registration `+0` resource owner for a
   native texture lease, and the state-slot `+8` token only for the original
   state-1 event. Translate to `gp_render_material` only when blend factors,
   alpha/stipple, colour key, depth test, and depth write are all known and
   supported. Enabled stippled-alpha state 33 still lacks a historical pixel
   pattern; fail closed on that case. Then compare bounded native and OEM
   pixels before enabling the hook for a user-facing run.
