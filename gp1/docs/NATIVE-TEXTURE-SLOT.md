# Registration-to-upload slot ownership

**Historical investigation status — clarified 2026-11-02.** The early bridge limitation below is historical. The active session owns registration records, slot links and guest mirrors through `engine_registration_owner.c`; see [NATIVE-REGISTRATION-OWNER.md](NATIVE-REGISTRATION-OWNER.md) and [NATIVE-RENDERER.md](NATIVE-RENDERER.md). The body below retains the original evidence and scope.

The current native `4A1CB4` hook in `src/render/engine_bridge.c` calls
`gp_engine_texture_register(textures, handle, 0, ...)` and returns before
the OEM body. The cache owns a revision-checked TEX/PAL/BMP lease and a GL
texture, but it does not create the OEM 72-byte registration record or the
later 24-byte texture-state slot. Those are separate identities. This is a
source-backed integration design plus a pure link decoder included in the
native library and unit suite; no bridge, session, generated, manifest, or
game state was changed here.

## The OEM link

| Stage | Source site | Identity and effect |
| --- | --- | --- |
| Registration | `4A1CD1..4A1D3A`, `generated/recomp_0104.c` | `57964C` is the last allocated registration index. `5429E0 + 72*index` has at `+0` the **address of the owner handle cell** passed in EAX. The descriptor address loaded from that cell is different. See `NATIVE-TEXTURE-REGISTRATION.md`. |
| Upload map | `4A2585`, `generated/recomp_0104.c` | Maps a record index to its 72-byte record address through `5669E0 + 4*index`. This map is not established by `4A1CB4` alone. |
| Slot preparation | `4A328A`, `4A32DE..4A32F6`, `generated/recomp_0106.c` | `4A3280` saves EAX as the candidate state-slot index and computes `24*index`. Its loops inspect registered records through the map and flags. |
| Slot fields | `4A3045..4A30B0`, `generated/recomp_0106.c` | The 24-byte record at `5694D0 + 24*slot` receives several values; its `+8` field is the legacy device binding token. The token depends on the upload/device path and must not be synthesized from an owner pointer or GL texture name. |
| Upload commit | `4A3671..4A36A9` and alternative `4A3EBA..4A3EFA`, `generated/recomp_0106.c` | Both paths OR registration byte `+4` with `0x30` and write a slot index at registration `+0x44`. The first branch may assign slot zero; a zero `+0x44` is therefore ambiguous. |
| Draw read | `499171..49919C` and `4993AE..4993E0`, `generated/recomp_0096.c` | `499138` reads the draw's registration index from a source field `+4`, selects `72*index`, reads record `+0x44`, selects `24*slot`, then reads slot `+8`. It compares that token with cache `579640` and emits render state `(1, token)` if different. |

The isolated `engine_texture_slot.c` performs only the last deterministic
read. It validates the registration index, exact owner-cell address, upload
flag bits `0x30`, slot bounds, and an independent caller-supplied
`upload_committed` predicate, then returns the registration index, slot
index, and token as **different fields**. It accepts slot zero when the
caller has genuine commit evidence. It neither creates slots nor treats the
token as a native GPU resource. `tests/native_texture_slot.c` covers slot
zero, a later slot, mismatched owner, missing commit, incomplete upload
bits, and bounds; optimized and ASan/UBSan runs pass. This is a bounded
source-derived decoder, not an original-function upload oracle.

## Safe bridge integration sequence

1. The session must own bounded registration records, the index count,
   upload-map entries, slot records, and separate validity/generation data.
   Reset them together when native graphics resources reset. Do not infer
   validity from a zero/nonzero `+0x44`: a fresh record has zero there, and
   slot zero can also be valid.
2. On `4A1CB4`, acquire the TEX owner by the EAX **handle-cell address**,
   validate an untagged descriptor and its exact source bytes, and run
   `gp_engine_texture_registration_apply` on staged records. Preserve its
   first-match reuse and accumulated flags. Commit record/count only after
   native resource registration succeeds; abort without publishing partial
   state if the lease or GL upload fails. Nonzero EDX maps to record byte
   `+4` bit `0x01`; it must not be rejected as an unknown generic mode.
3. The original `4A3280`/related upload path cannot simply execute in the
   native session, which has no DirectDraw/Direct3D device. A native upload
   owner needs an independently validated mapping from the registered
   owner to an active GL lease **and** a separate logical device-token
   namespace. It should mark a slot committed only after upload and mapping
   succeed, with a generation that invalidates stale records on reset or
   resource replacement. The OEM's numeric token cannot be reconstructed
   from the registration function or chosen as a GL texture ID.
4. At a textured draw, use the draw's source registration index, validate
   the owner and active lease, decode the slot link with the independent
   commit predicate, and feed the token only to the ordered logical
   material-state transition. Bind the native image through the owner-cell
   handle and its revision-checked texture cache. The token is never a
   lookup key for `gp_engine_texture_find_handle`.

This sequence is a design, not an authorization to enable `499138` yet.
The OEM upload's branch and token creation require further device/path
evidence, and the inherited material/depth state must pass its separate
go/no-go checks. A bounded original `4A3280` oracle would require live COM
surface/device creation, so this slice does not claim upload parity or add
a misleading original-function fixture. Existing docs that call record
`+0` a “resource pointer” should be read as the owner **handle-cell
address**: the `4A1D3A` instruction writes EAX, while `4A1CC9` separately
dereferences EAX to reach the descriptor.
