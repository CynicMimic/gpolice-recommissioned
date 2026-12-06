# OEM texture registration record at `4A1CB4`

**Historical investigation status — clarified 2026-11-02.** The isolated decoder described below is now used by the native registration owner. Its original-code evidence remains useful, but the statement that it is unwired describes the earlier checkpoint. See [NATIVE-REGISTRATION-OWNER.md](NATIVE-REGISTRATION-OWNER.md). The body below retains the original evidence and scope.

The isolated decoder in `src/render/engine_texture_registration.c` models the
72-byte record stage of the v1.19.2 OEM function `4A1CB4`. The original
executable is pinned to SHA-256
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`;
the unhooked lifted body is pinned by `resource_entry_source_sha256` in
`src/render/oem-seams.json` to
`5436680fc2804a3644a732e02563e0e7f06845b9d648c27a1f86582746934a7b`.
This module is **not wired into the native bridge**.

## Identity, creation, and reuse

The OEM's EAX is an address of a resource-handle cell. At `4A1CC9`, it loads
the descriptor address from that cell; at `4A1D3A`, it stores the **cell
address**, not the descriptor address or device texture token, at record
offset `+0`. The search at `4A1CD1..4A1D06` compares this EAX address with
record `+0`, ascending from index 1 through `57964C`. A matching record is
reused, including when descriptor bytes have changed. Index 0 is not
searched; `57964C` is the last allocated index, not a count of entries
starting at zero.

If absent, `4A1D0A..4A1D3A` increments `57964C`, selects
`5429E0 + 72*index`, zeroes all 72 bytes, and writes the owner. The initial
record has `+8=1`, `+0x10=0`, and IEEE-754 float width/height at `+0x1C`
and `+0x20`, obtained from unsigned 16-bit descriptor fields at `+0/+2`
(`4A1D3C..4A1D6B`). Its `+0x44` state-slot index stays zero here; later
upload paths assign it. On reuse, width, height, owner, slot index, and all
other fields are preserved. Only `+0x14` and additive flag bits are changed
by this function.

The common post-search tail at `4A1D6E..4A1DDD` writes `+0x14=1` when
mode byte `5796DC` has bit `0x20`, otherwise `2`. Descriptor byte `+6`
bit `0x10` overrides it to `2` and sets record byte `+4` bit `0x04`.
Other flag transfers are:

| Input | Record effect |
| --- | --- |
| descriptor `+6 & 0x20`, or nonzero EDX registration flag | `+4 |= 0x01` |
| descriptor `+6 & 0x01` | `+4 |= 0x02` |
| descriptor `+6 & 0x40` | `+5 |= 0x01` |
| descriptor `+7 & 0x02/0x04/0x08` | `+5 |= 0x10/0x20/0x40` respectively |

The nonzero EDX branch is at `4A1E09..4A1E0B`. It reaches the same `+4`
bit `0x01` path as descriptor `+6 & 0x20`; it is not a generic alpha or
colour-key setting. Existing flag bits are ORed, not reset. The only
new-record clear of byte `+4` bits `0x30` is part of zero-initialization
at `4A1D33..4A1D65`.

## Validation and boundaries

`tests/native_texture_registration_original.py` executes the unhooked,
hash-pinned OEM `4A1CB4` body against the native decoder and compares the
entire table byte for byte, including untouched index 0, existing records,
new-record clearing, and `57964C`. It covers 8,192 deterministic cases:
3,823 creations, 4,369 reuses, and 2,731 nonzero registration flags. It
passes optimized and ASan/UBSan builds. `tests/native_texture_registration.c`
covers basic mode, force, reuse, and invalid-owner behavior, also passing
optimized and sanitized builds. These are bounded registration-record tests;
there was no game run or GL pixel check.

The original `4A1CC0..4A1DED` tagged-handle branch calls `47F8B8`, which
may change the handle cell before the lookup. This decoder accepts only an
already resolved **untagged** cell and does not model pointer tagging or
resource reference counts. The original `47F888` lifetime call at
`4A1DDF` is stubbed in the record oracle; it is outside this record stage.
This module also excludes TEX/BMP/PAL leases and revision handling, texture
upload, the later `+0x44` state-slot assignment, physical device binding,
render-state packets, and native draw translation. Callers must resolve and
validate the owning resource separately before using any record data.

The decoder validates table capacity and owner nonzero, and leaves outputs
unchanged on rejection. This is a native safety bound; the OEM's fixed table
has no corresponding explicit capacity check in `4A1CB4`. The module does
not claim that every possible OEM error or malformed descriptor has been
reconstructed.
