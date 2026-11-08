# Original movie kernels in native C

The native startup reached the original `INTA.MPG` decoder and stopped at its
indirect call at original address `0x004f1c1a`. This was a real generated-code
boundary. The original program constructs 256 x86 routines in a decoder arena;
it was not a damaged function pointer. The captured mask-3 target was
`0x121bcb51`, but allocation addresses are not part of the implementation.

## Original evidence and recovered operation

`sub_004E9F70`, original bytes `0x004e9f70` through `0x004ea294`, constructs
the complete family. It receives the decoder context in EAX and lookup-table
base in EDX. Its caller at `0x004d881c` supplies globals `0x0052a65c` and
`0x00802cd4`. The generator obtains 40,000 bytes for code and 1,024 bytes for
256 dispatch pointers from the decoder arena allocator at `0x004d9004`.
Globals `0x0052b01c` and `0x0052b018` receive those allocations.

Each dispatch index is an eight-bit sparse coefficient mask. Index zero emits
only RET. The other 255 routines implement the following integer operation:

1. Select coefficient rows indicated by the mask, in ascending order. Row
   stride is 16 bytes; columns contain 16-bit coefficients.
2. Mask each coefficient with `0x7ff0` and add it to a row-specific lookup
   slab at `lookup + row * 0x8000`.
3. Sum four consecutive 32-bit lookup values across selected rows, with
   ordinary unsigned 32-bit wrapping arithmetic.
4. Store the four words at `context + 0x120 + 8 * (EBX - input_base)`.
   Advance EBX by two and repeat until its low four bits are zero.

The generator patches the constant
`context + 0x120 - 8 * MEM32(context + 0xa0)` into each nonzero routine.
It aligns loop bodies to four bytes and chooses a short or long backward
branch according to the number of selected rows. There are no further
opcode choices dependent on movie content. This is consistent with a sparse
inverse-transform lookup stage; the exact integer operation above, rather
than the inferred codec-stage name, is the implementation contract.

The original body prefetches the next coefficient before consuming the current
lookup. The C worker preserves that ordering, including the final prefetch
past the last column. Final EAX/ECX/EDI/EBP contain the last four sums; EDX is
the final destination, ESI the prefetched lookup address and EBX the following
16-byte boundary. RET advances ESP by four. The final TEST supplies the
defined arithmetic flags; x86 leaves AF undefined. Mask zero preserves all
other modeled registers and flags.

Local evidence is in `evidence/movie-generator-disassembly.txt`,
`evidence/movie-target-gdb.log`, `evidence/movie-state-gdb.log`, and the private
`local/movie-heap.bin` capture. Those binary-derived files remain local.

## Registration and lifetime

`src/movie_kernel.c` supplies a fixed native C worker. The compiled original
generator still runs and its output stays nonexecutable guest data.
`gp_movie_bind(context, lookup)` runs immediately after the original generator
returns. It verifies every dispatch-table slot, alignment byte and generated
routine against the established finite template with the current context and
lookup constants. The captured family occupies 39,519 bytes including padding.

The template is only a recognizer: no guest opcode selects a native operation
or control-flow path. A dispatch can resolve only an exact registered entry,
and its table slot, current global allocation identities and bytes must still
match. Unknown addresses, instruction interiors and altered routines remain
strict dispatch failures. Binding itself leaves modeled CPU state unchanged.

Original caller `0x004abe27` invokes `sub_004D8780`, which performs setup,
the movie loop through `sub_004D9BF8`, and file cleanup before returning.
The surrounding caller then performs additional cleanup at `0x004abe31` and
`0x004abe36`, and conditionally frees its owned arena at `0x004abe41`.
`gp_movie_unbind()` therefore runs immediately after call `0x004abe27`, before
either free or caller reuse, including when an externally owned arena was
used. It revokes all aliases without touching modeled CPU state. Each later
movie must complete a fresh validated binding.

The persistent generated-source hooks belong in `scripts/integrate_native.py`.
The movie header must appear after the generated file's
`#define RECOMP_GENERATED_CODE` and `#include "recomp_types.h"` so register
aliases are established before that header's include guard is set.
Host manual lookup uses the normal serialized machine execution context.

## Tests and current limits

`tests/movie_kernel.c` tests all 256 masks and eight starting columns, totaling
2,048 cases, with constructed lookup values that exercise indexing and integer
overflow. It checks every output word, untouched column prefixes, final
registers, arithmetic flags and the zero-mask return. It needs no game files.

`tests/movie_kernel_differential.py` compares the C implementation with the
captured original routines in an isolated, offline Unicorn x86-32 oracle.
Unicorn is a test dependency only; neither it nor an instruction interpreter
is linked into the native game. The original instruction bytes are never
executed as host machine code. Run from the native project root:

```sh
.venv/bin/python tests/movie_kernel_differential.py \
  --heap local/movie-heap.bin \
  --report evidence/movie-kernel-differential.json
```

The command's default addresses describe the retained capture; supply its
explicit address options for a different capture. The report records the
heap hash and addresses. All 8,192 cases pass: every mask, all eight column
suffixes and four captured/random/overflow-heavy input and lookup patterns.
Each compares the eight integer registers, defined flags and DF, and the
entire 384 KiB captured heap. It also checks rejected corrupt registrations,
unknown/interior targets, changed code/table/global identities, preservation
of CPU state during bind/unbind, revocation of all aliases, and fresh rebinding.

This establishes the finite kernel replacement, not complete movie decoding,
timing, audio synchronization, rendered image correctness or gameplay. The
offline oracle covers one captured allocation generation; the C test also
exercises arithmetic at different addresses. Original guest buffers and raw
oracle captures must not be distributed with the source.
