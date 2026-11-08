# Native texture registration owner

`engine_registration_owner.c` joins the source-backed `4A1CB4` record decoder
to the native TEX/PAL/BMP cache. The original 72-byte record creation and
first-match reuse are checked against the hash-pinned lifted OEM body by
`tests/native_texture_registration_original.py` (8,192 cases). The later
OEM upload paths depend on the original Direct3D device, so the map, slot,
and binding token produced here are **native ownership**, not claims of
historical device-token values.

The owner keys records by the untagged *address of the TEX handle cell*,
matching OEM `4A1CD1..4A1D3A`. It acquires an exact 32-byte descriptor with
a nonzero address and revision, stages the 72-byte record and count, then
asks `gp_engine_texture_stage` to acquire TEX/PAL/BMP identities without
decoding pixels or allocating a GL texture. It publishes only after the staged
entry matches the descriptor revision and dimensions. The original `4A1CB4`
creates records without uploading bitmap pixels. Native dedicated images are
uploaded on first draw through `gp_engine_texture_ensure`; the OEM atlas
preparation at `4A202C` is a native no-op. A reused record with changed
dimensions is rejected. A descriptor relocation with unchanged content
revision retains the same logical token; the cache updates its address
without a new upload. A failed mirror callback leaves the owner uncommitted; the
calling session must abort because guest-memory writes might be partial.

Index zero is reserved, as in the OEM search. The 72-byte record region from
`5429E0` to the `5669E0` map holds exactly 2,048 entries; the 4-byte map
region ends at the `5689E0` frontend image table after the same 2,048 entries.
The native safety bound therefore permits indexes 1–2,047 and rejects index
2,048 before it could overwrite an adjacent original table. The native TEX
metadata cache has 2,048 entries, while lifecycle eviction prevents inactive
mission entries from accumulating across resets. The renderer has 2,303
allocatable GPU slots so 2,047 TEX images, 100 frontend image slots, four
master-pack images, and one movie image can coexist with room to spare.
On commit the owner preserves the decoder's record fields, sets upload bits
`+4 |= 0x30` (OEM `4A3671..4A36A9` and `4A3EBA..4A3EFA`), and writes its
native slot index at `+0x44`. Native slot index equals registration index;
the 24-byte slot's `+8` and `+12` hold a logical token from a monotonic
namespace starting at `0x71000000`. This token is **never** the GL texture
name, descriptor address, or owner-cell address. Reusing an unchanged cache
source identity preserves it. A changed descriptor or PAL/BMP revision
changes it before the replacement image is uploaded; the cache releases the
prior GL texture on a changed stage. Reset clears the active count and record
owner dwords, preserving slot identity across a frontend reinitialization;
the session evicts inactive mission images when entering the next mission.

The mirror callback receives a commit event with the full record at
`5429E0 + 72*index`, the 24-byte slot at `5694D0 + 24*slot_index`, and the
map cell at `5669E0 + 4*index`. The event also carries the active TEX
descriptor address, whose `+4` low 16 bits receive the registration index
on the reached OEM `4A202C` preparation path at `4A256F`; the ordinary
`4A2557` branch falls through that write. The callback should call
`gp_oem_resources_mirror_tex_index(owner, handle_cell, descriptor_address,
index)` after successful native metadata staging. It updates both guest +4 and the
pinned resource snapshot, so this OEM runtime bookkeeping field does not
spuriously advance the TEX image-content revision on the next acquire.
The map cell must contain the **record
address**, as consumed by OEM `4A2585`. The callback publishes the updated
`57964C` last. OEM `4A1E10` clears only record dword `+0` for active
indices and then zeroes `57964C`; it leaves descriptor `+4`, record `+0x44`,
the map cell, and the slot intact. Native reset mirrors exactly those guest
writes. The registration owner retains a high-water bound and the owner-cell,
revision, and token of each slot until a later registration overwrites it or
a new game image set replaces the cache. `49EABD..49EAF4` reads the retained
descriptor index, record `+0x44`, and slot after this reset. Indexed polygon
links still require the matching guest record and staged handle/revision.
For direct UI images, the native owner also keeps a per-handle logical token
independent of the guest table index. Reusing index 77 for a different image
does not revoke an already-uploaded native image held by another handle. Its
logical token remains stable while the staged descriptor/image revision is
unchanged, and a replacement issues a new token. This is native ownership,
not a claim that the OEM device token survived or had the same numeric value.

The original game-mode request at `457E33` precedes the `4A1E10` reset that
starts the mission image set; native session consumes a one-shot image-reset
marker there. The game flag alone remains set through teardown and therefore
cannot identify the return-to-menu reset. The return reset preserves staged
native images needed by still-live frontend sprite handles. In the private
3200x2000/MSAA2 replay, the game-entry reset dropped the previous 260/255/5
registration blocks, the mission registered 891, and the return retained
those 891 plus five new frontend registrations. The campaign menu rendered
again at `local/stage3/native-return-cache-proof-04`, frame 62. This bounds
that observed cycle; repeated mission loads and later content still need
runtime capacity checks and explicit unload/replacement evidence. A tagged
OEM CPU handle can become unloadable after the mission while the native GPU
image still exists. The native draw uses that owned image; if no uploaded
image exists or its recorded revision no longer matches, it fails closed.

Atlas placement/scale fields are intentionally absent. The native cache
uploads each physical image on its own, and `engine_textured_variants.c`
uses unsigned 16-bit corner UVs normalized by `1/255`. Its hash-pinned
8,192-case original oracle compares this domain with OEM record scale set
to `1/255` and zero atlas offset. That fixture does not prove
parity for arbitrary OEM atlas placement; the native dedicated texture
removes atlas placement by construction. TEX transpose flag bit 1 is
handled by the sprite/quad decoders, but the textured-polygon decoder has
no transpose branch and its oracle does not vary that flag. Transposed
textured polygons remain an explicit integration boundary.

`tests/native_registration_owner.c` checks stage failure before commit,
source-record fields, map/slot event addresses, unchanged reuse, descriptor
relocation, descriptor and image-only replacement tokens, stale-token lookup,
mirror failure,
multiple owner cells, resolution, and reset. It passes `-O2` and ASan/UBSan
standalone builds. LeakSanitizer is disabled in the ptrace test environment;
the test balances every resource acquire/release and destroys the owner.
`tests/native_texture_stage.c` checks metadata-only registration of an
inconsistent source BMP, strict first-use failure, healthy first upload,
unchanged reuse, and PAL/BMP revision replacement at `-O2` and ASan/UBSan.
The private GL pixel fixture passes 0x and 4x MSAA; exact 2x is unavailable.

Live boot24 reached `TEX domestar` ID7054: descriptor 16x16, flags `0x41`,
palette count 3; BMP header `1,16,16,3,1,2`, size 140 bytes. That is 12 plus
128 packed4 bytes, while descriptor bit2 requests 256 indexed8 bytes in the
OEM `4A3D62` upload loop. Metadata registration now accepts this original
resource and upload still fails explicitly if it is actually drawn. Neither
arbitrary packed4 decoding nor an undocumented row flip has been introduced.
No historical device-token parity is claimed.
