# Mixed material-cache handoff oracle

`tests/native_material_sequence_original.py` runs a bounded, isolated
original-code sequence: indexed line `495020`, UI quad `49C778`, then the
textured polygon `499138`. It extracts the original lifted bodies from
`generated/`, removes only native-hook guards, and verifies their hashes
against `src/render/oem-seams.json`. The original `49BC80` helper is also
hash-pinned in the test. The test checks the original executable SHA-256
before loading its mapped image into a private 8 MiB memory arena. It does
not start the game or create a graphics device.

The sequence begins with an explicit OEM cache word `57963C`, device token
`579640`, and selected alpha state `5429C8` (27 or 33). The logical tracker
receives matching initial events, so the starting physical state is not
inferred from cache bits. For the line, the existing
`gp_engine_material_line_variant` updates its tracker and cache. The UI
and textured event decoders then receive the *resulting* cache/token; their
ordered events are applied to the same tracker. After each original call,
the oracle compares `57963C`, `579640`, and every emitted state command
against the projected cache and event list. Packet buffers are reset
between draws, while OEM cache words and the logical state persist.

Run from the repository root with `.venv/bin/python
tests/native_material_sequence_original.py`; add `--sanitize` for
ASan/UBSan. Both modes passed 512 three-draw sequences and 3,072 ordered
events. In all 512 sequences, replaying `499138` with the cache left at the
*post-line* value (as if hooked `49C778` had skipped its OEM side effects)
produced a different event list or final cache/token than replaying from
the correct post-UI state. Thus the standalone decoders compose exactly
for this bounded path, and a stale hook cache is observably unsafe.

This proves cache and command handoff for the specified synthetic inputs;
it does not establish the actual game-session starting material, render
state 14 (`ZWRITEENABLE`), the transitions omitted by the native `494A18`
session hook, or the
pixel behavior of state 33 stippled alpha. It is not a readiness claim for
enabling `499138` in the bridge. The minimum integration requirement remains
a session-owned state tracker with source-backed initialization and ordered
events for every reached prior writer, including that session hook.
