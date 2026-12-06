# Mutable renderer operands

The OEM executable writes palette addresses, masks and drawing constants into
its own instruction operands. The generated C originally retained the shipped
placeholders (`0x12345` and `0x3039`). The first observed mission-loading failure
was the palette lookup at `0x004C8894`, after its prologue had written the real
palette address to `0x004C8896`.

`scripts/integrate_renderer.py` translates the verified mutable operands into
ordinary native data reads. The original guest stores remain unchanged. There
is no runtime instruction decoder, interpreter, JIT, executable guest memory,
or replacement rendering algorithm.

## Scope and evidence

`evidence/renderer-operand-manifest.json` records the exact original store bytes,
target fields, consuming instruction bytes and instruction addresses. The
supported executable SHA-256 is
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.

Two static surveys were performed:

* Decode the 292,068 distinct original instruction addresses present in the
  generated C: 219 direct absolute stores into the executable section, with
  125 unique target fields.
* Independently sweep the executable section linearly, decoding 315,796
  instructions: no additional direct store candidates.

The fields affect 116 original instructions, copied into 605 generated
instruction expansions across six files because of alternate entry functions:

* 113 instructions have a mutable trailing 32-bit immediate or displacement.
  Their complete native expansions, including flag snapshots, use the pinned
  lifter's existing `patch_sites` implementation.
* `0x004F210E` and `0x004F2112` select an EBX/EDX base and displacement 12/14.
  Explicit C selections reproduce these finite original variants. Other
  selector values abort.
* `0x004F21CA` selects JS or JNS. Explicit C tests the current lazy sign flag
  and the original selector byte. Other opcode values abort.

Seven targets at `0x004E4AB4..0x004E4ACC` are zero-initialized embedded data
between the preceding return and the next routine. Their consumers already use
ordinary `MEM32` reads; they need no instruction translation. Nine of the 219
stores write these seven fields.

This is a bounded static inventory. It does not establish the absence of
indirect code writes, unreachable code, or other dynamically produced code.
The separate native movie-kernel integration has its own evidence and scope.

## Integration guarantees

Run after the normal C generation and native movie integration:

```sh
.venv/bin/python scripts/integrate_renderer.py --exe "$EXE"
```

`--check` validates and reports planned changes without writing. `--generated`
selects an isolated output directory. `--report` writes the counts as JSON.

The script checks the complete executable hash, every recorded store and
consumer byte sequence, and the whole expected generated expansion for every
copy. It plans all edits before writing any file. An unknown expansion or a
missing instruction refuses integration. Repeating a successful integration
performs no writes. Alternate entry functions receive the same operand reads.

## Validation

The tests use original x86 instructions as the Unicorn reference and compile
the native C separately. They do not execute original bytes on the host CPU.

* `tests/renderer_operands.py`: all 116 sites, four vectors each, 464/464 pass
  at both `-O0` and `-O2`. Every modeled integer register and defined flag is
  compared. AND's architecturally undefined AF is excluded. Five unsupported
  selector mutations each terminate with SIGABRT.
* `tests/renderer_snapshot.py`: replay the exact first mission-entry capture
  for `sub_004C862A`. All registers, flags and all 98 changed memory bytes
  match at `-O0` and `-O2`. The previously failing lookup executes 23 times.
  The capture's 403 instruction encodings are also checked against the
  original executable, allowing only the manifest's mutable fields.
* The snapshot test with `--unpatched` fails with 23 wrong framebuffer bytes.
  Its isolated arena maps low guest addresses as zero, so this negative control
  produces wrong pixels instead of the live runtime's unmapped-address crash.
* `tests/renderer_integration.py`: an isolated six-file fixture verifies dry
  checking, initial application, no-write idempotence, no-write comparison,
  and refusal of an unsupported binary or altered generated expansion before
  any file changes.
* `tests/renderer_inventory.py` reproduces the static surveys and compares the
  recorded manifest with freshly decoded original bytes.

Curated results are indexed by `evidence/renderer-operand-verification.json`.
The private live capture remains under `local/renderer-entry`; its hashes are
recorded in the snapshot evidence. This routine-level evidence does not prove
complete renderer fidelity, mission completion, or playable game behavior.
