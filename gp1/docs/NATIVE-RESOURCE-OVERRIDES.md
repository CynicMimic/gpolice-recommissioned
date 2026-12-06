# Optional native resource overrides

The C036 capability is ported directly to the original compiled resource loader.
`[Resources] Enabled=false` remains the selected default. No replacement font
artwork has been selected or added. If enabled, `GPoliceOverrides.bin` is read
beside the native INI, before changing to the original data directory.

The GPBMP001 pack format and five permitted bitmap IDs are unchanged: 6947,
7236, 7270, 7304 and7306. `src/resource_override_catalog.h` preserves the prior
catalog's sizes, original CRC32 values, twelve-byte headers and encoded resource
locations. This is a closed catalog; arbitrary resource IDs are not supported.

The hash-pinned integration inserts a normal C call at OEM47FAE6, after the
resource read/decompression and before relocation. It passes the original
loader header at EBP+5A and completed allocation through ECX. The host copies
replacement bytes into that existing allocation only when its location, size,
header, original CRC and zero relocation count match. Original allocation,
handles and destruction remain authoritative. No executable patch, API wrapper,
alternate decoder or relocated pointer is introduced.

The parser bounds the file and entry sizes, reads little-endian fields, rejects
unknown IDs, duplicates, bad CRCs/headers, truncation and trailing bytes. Any
failure disables the whole pack and preserves original resources. A missing
opt-in pack logs the fallback. When disabled, the loader hook does no resource
read or copying. No original data file is written.

`tests/resource_overrides.py` verifies successful substitution and every identity
gate, atomic fallback after a previously valid pack, and rejection at every
truncation length. Its synthetic original fixture has a solved CRC; it contains
no original artwork and does not claim visual font acceptance. The selected
disabled mode requires no user test; supplying future artwork requires opt-in
visual verification.

The parser, catalog and guards are portable C. The future Windows host must
implement the same checked-memory boundary and configuration-relative path;
no Windows execution has been performed.
