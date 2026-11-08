# Original campaign compatibility matrix

This matrix separates original resource coverage from actual native gameplay.
Mission 1's primary chain is complete on the accepted Linux build. On 2026-11-01,
the user reported completing Mission 2 and saving, with good visuals and play.
The only reported issue was excessive loadout weapon rotation speed. Mission 2
completion and saving are user-reported; reload, optional objectives and the exact
running binary hash were not independently verified. A later private direct-renderer
check confirms the saved LevelCompleted2 slot and loads it into M3. Later mission
completion remains untested.
The user owns campaign progression testing from this point. Engineering will
provide playable candidates, crash diagnostics and bounded private regression
checks, then record user-reported outcomes here without inferring completion
from a short launch or a static resource audit.

The census reads the preserved OEM files without launching the game or writing
a save. It validates **137,751 distinct file-backed resource records** selected
by **56 mission-related RDA tables**. All source hashes were checked again after
the audit. The metadata is in
[`campaign-inventory.json` (reference)](HISTORICAL-REFERENCES.md#ref-0c28a832d54a); original payloads
remain private in their original containers.

## Actual original selection and extra catalog entries

The executable's mission selector at `0x509EC0`, read by the original loader at
`0x458168`, selects M1–M35, five training tables T1–T5, six secret tables S1–S6,
and five recorded-demo scenes REC1–REC5. T1 occupies slots 35 and 36; this does
not establish two distinct training missions. The menu and gameplay use different
one/zero-based mission indexes, so a displayed number is not written into guest
state by these tools.

The handles are **not one contiguous ID array**. Original `0x47F1F0` registers
56 pages listed at `0x51DAF4` (count at `0x51DAF0`); each page holds 256 handles.
`0x4714B4` resolves the resource ID's high/low bytes through those pages. The
census reverses this mapping and verifies that every selector entry names the
expected type of resource. A simple pointer subtraction silently maps many
later missions to unrelated assets and must not be used.

T6–T10 are named catalog entries but their tables contain no bound assets or
mission script, and the inspected original selector does not select them.
They are listed separately as empty placeholders. The six secret missions and
recorded-demo scenes are included for coverage, without claiming that their
menu unlocks or playback paths have been tested. The original selector proves
resource selection, not current user-facing accessibility.

T1/T3 share object/event layouts. The pairs M6/REC4, M18/REC2, M19/REC3,
M24/REC1 and M31/REC5 also share those layouts. The probe matcher refuses an
ambiguous match; those entries additionally need the read-only current selector
or GRD/menu evidence to distinguish them. M2's observed match is unique.

## Per-mission results

“Static” means that the RDA's file-backed bindings, record headers, payload and
relocation spans, and MOB event/command pointers passed the bounded parser.
It does not mean the native game loaded or completed the mission. Bound resources
include all entries supplied by that mission table; they are neither resident
memory counts nor a proof of complete transitive dependencies.

| Mission/table | Original selector slot(s) | Bound resources | Events / commands | Native runtime evidence |
|---|---|---:|---:|---|
| M1 | 0 | 3,224 | 95 / 298 | Primary completion; secondary unaccepted |
| M2 | 1 | 3,113 | 97 / 310 | User reports completion and saving (2026-11-01); reload/secondary objectives unverified |
| M3 | 2 | 2,781 | 70 / 239 | Copied slot2 loads; bounded49s native flight, no completion claim |
| M4 | 3 | 3,191 | 82 / 252 | Untested |
| M5 | 4 | 2,295 | 55 / 200 | Untested |
| M6 | 5 | 3,036 | 103 / 274 | Untested |
| M7 | 6 | 2,866 | 107 / 256 | Untested |
| M8 | 7 | 3,042 | 95 / 284 | Untested |
| M9 | 8 | 3,068 | 90 / 280 | Untested |
| M10 | 9 | 3,079 | 19 / 65 | Untested |
| M11 | 10 | 2,652 | 38 / 154 | Untested |
| M12 | 11 | 2,507 | 57 / 200 | Untested |
| M13 | 12 | 2,752 | 71 / 214 | Untested |
| M14 | 13 | 2,887 | 55 / 225 | Untested |
| M15 | 14 | 2,834 | 65 / 266 | Untested |
| M16 | 15 | 3,143 | 91 / 386 | Untested |
| M17 | 16 | 2,848 | 101 / 353 | Untested |
| M18 | 17 | 2,479 | 74 / 260 | Untested |
| M19 | 18 | 2,495 | 63 / 213 | Untested |
| M20 | 19 | 2,549 | 118 / 495 | Untested |
| M21 | 20 | 2,572 | 73 / 240 | Untested |
| M22 | 21 | 2,851 | 84 / 224 | Untested |
| M23 | 22 | 3,326 | 66 / 192 | Untested |
| M24 | 23 | 3,064 | 49 / 167 | Untested |
| M25 | 24 | 3,148 | 71 / 206 | Untested |
| M26 | 25 | 3,100 | 50 / 199 | Untested |
| M27 | 26 | 2,610 | 45 / 156 | Untested |
| M28 | 27 | 2,865 | 67 / 232 | Untested |
| M29 | 28 | 2,758 | 58 / 217 | Untested |
| M30 | 29 | 2,838 | 82 / 310 | Untested |
| M31 | 30 | 3,265 | 33 / 147 | Untested |
| M32 | 31 | 3,287 | 49 / 152 | Untested |
| M33 | 32 | 2,694 | 35 / 161 | Untested |
| M34 | 33 | 2,784 | 47 / 182 | Untested |
| M35 | 34 | 2,266 | 49 / 230 | Untested |
| T1 | 35, 36 | 1,257 | 53 / 171 | Untested |
| T2 | 37 | 1,253 | 22 / 77 | Untested |
| T3 | 38 | 1,801 | 53 / 171 | Untested |
| T4 | 39 | 1,478 | 16 / 63 | Untested |
| T5 | 40 | 1,425 | 27 / 120 | Untested |
| T6 | None | 0 | — | Empty catalog placeholder |
| T7 | None | 0 | — | Empty catalog placeholder |
| T8 | None | 0 | — | Empty catalog placeholder |
| T9 | None | 0 | — | Empty catalog placeholder |
| T10 | None | 0 | — | Empty catalog placeholder |
| S1 | 41 | 2,767 | 4 / 10 | Untested |
| S2 | 42 | 2,765 | 71 / 244 | Untested |
| S3 | 43 | 2,761 | 68 / 215 | Untested |
| S4 | 44 | 2,264 | 55 / 199 | Untested |
| S5 | 45 | 3,002 | 26 / 88 | Untested |
| S6 | 46 | 2,154 | 9 / 30 | Untested |
| REC1 | 47 | 3,052 | 49 / 167 | Untested |
| REC2 | 48 | 2,543 | 74 / 260 | Untested |
| REC3 | 49 | 2,550 | 63 / 213 | Untested |
| REC4 | 50 | 3,088 | 103 / 274 | Untested |
| REC5 | 51 | 3,266 | 33 / 147 | Untested |

The Mission 1 acceptance record is
[`mission1-completion.json` (reference)](HISTORICAL-REFERENCES.md#ref-28e1daa3154e). Only the
primary objectives completed; the optional Epsilon branch is still unaccepted.
The Stage 3 baseline ran `c17bff62884e3097636f5a98ca45c68df96099fe8d1698d9b830efe269cb935a`
for 40.175 seconds in `local/stage3/baseline-mission2`. **118 samples** match M2's
exact original object offsets/IDs/categories and all **97 event offsets/IDs/
conditions** after subtracting the loaded MOB base. The audit matches this layout
against every inventoried script; it does not trust the test directory's name.
M1 has 95 events and a different player record. M2 produced 99 distinct player
positions, ended paused, and retained completed-objective mask zero and mission
accomplished zero. The probe produced real PCM through the isolated silent sink
and was deliberately cleaned up at its time limit; no natural game-exit test or
mission completion is inferred. Raw captures, actions and observations remain
under the ignored local probe directory.

The post-ownership-repair Stage3 build was checked again in
`local/stage3/reference-regression9`: 98 stable samples match M2's exact original
object/event layouts and selector, with82 distinct positions. The run paused
and then exited0 on a real window-close request. Primary-completion mask and
mission-accomplished remain0. This strengthens the bounded movement/lifecycle
regression; it does not advance M2 to completed. See
`evidence/reference-regression-stage3.json`.

## Script coverage and remaining gaps

The original condition-name table at `0x50A4D0` has 25 entries; the command-name
table at `0x50A598` has 41. The indexed command jump table is `0x462B30`.
Across the 51 nonempty scene tables, the audit encounters **38 command opcodes**
and **23 top-level condition opcodes**. All 41 original command jump targets have
instruction labels in the current generated C. This is a static coverage check;
it is not runtime coverage, complete indirect-callback coverage, or proof of
command correctness. Wreck, IncrementCount and SetCount do not occur in the
inventoried command arrays. Destroyed and Wrecked have distinct original meaning;
a command named Crash is a scripted gameplay action, not evidence of a host crash.

The census validates linked object counts/cycles, event-table bounds, duplicate
event pointers, command-array bounds and known opcode ranges. It does **not**
evaluate command arguments, follow nested And/Or condition semantics, verify
all authored resource-reference types, simulate triggers or force success flags.
The six recovered compiled callbacks in
[`callback-integration.json` (reference)](HISTORICAL-REFERENCES.md#ref-fa8fb0027b4e) address the
known combat crash; their presence alone cannot certify every mission callback.
All newly reached missing callbacks must retain explicit diagnostics and be
recovered from the original instructions.

## Suggested user progression paths

1. **Mission 3 from the user-reported completed Mission 2 save:** continue through the
   normal Load Mission, briefing and loadout flow using a separate seed copy.
   Record the objective chain, failure/retry, debrief, save and next-load result.
   This is immediately reachable without cheats or altered progression.
2. **Training T4 and T5, then T1/T3:** use the original Training selection and
   identify the loaded script from the observed layout and original selection.
   T4 contains Identify and
   ReArm paths; T5 adds Explode and DecrementCount; T1/T3 exercise many Collided
   conditions and Special commands. These are complementary script-path targets,
   not claims that every lesson is identical or already passed.
3. **Mission 6 when reached through ordinary progression:** it contains both
   ChangeLight commands in the campaign census, along with SetShield, providing
   a focused lighting/state-change test beyond the initial missions.
4. **Mission 20:** its 118 events and 495 authored command occurrences make it
   the largest campaign script in this census. Test competing objective/failure
   branches, repeated scene transitions and retained resources.
5. **Mission 29, then Mission 35:** M29 is the only campaign table using MakeScanned;
   M35 covers the final campaign mission and its ending/save transition. Both
   still need normal mission entry and complete gameplay.

For engineering-run private checks retain executable/settings hashes, source-save
hash, original mission layout identity, delivered ordinary inputs, visual
evidence, objective transitions, audio route/PCM evidence, outcome and
owned-service cleanup. For user progression reports, record the mission,
candidate build, observed objectives and outcome, plus a save or crash log when
available. Keep
“entered”, “bounded flight”, “branch passed”, “primary complete”, “secondary
complete”, “failed/retried”, and “saved/reloaded” as separate results. Start the
next run from an existing unmodified user save or normal mission selection.
A tool that sets mission, player, objective, gate or health memory cannot create
acceptance evidence. Full-campaign compatibility remains open until the matrix
contains the required real gameplay evidence; these representative paths only
prioritise debugging.

## Regeneration and parser checks

Run from the native-recomp directory, with the preserved original data directory
(which contains RES.RDI in addition to the runtime assets) and exact OEM EXE:

```sh
python3 scripts/audit_campaign.py --source /path/to/original/game-data \
  --exe /path/to/original/gpolice.exe \
  --probe local/stage3/baseline-mission2 \
  --output evidence/campaign-inventory.json
python3 tests/audit_campaign.py
```

The optional `--probe` can be repeated for completed probe directories. It only
reads reports and observations; it never launches or controls a game. The EXE
must match the recorded OEM SHA-256 before any fixed address is used. Container
filenames are bounded basenames, locators must match record headers, every
payload/relocation span is checked, malformed data fails visibly, and output
inside the original source directory is rejected. The 15 parser tests cover
truncated/oversized tables, unsafe names, locator mismatches, invalid relocations,
linked-list cycles, duplicate events, unknown opcodes and false mission naming.
They also check shared-layout disambiguation against the stable original mission-selector slot. They use synthetic fixtures and never access a running game or user save.

Windows work is deferred. The RDR/RDA/RDI parsing, little-endian fixed-width
fields, original handle-page mapping and mission layout signatures are portable
findings. Native process observation currently depends on Linux `/proc`; a
future Windows observer needs its own read-only host adapter and acceptance.
No Windows support is claimed by this census.

## Direct renderer: current saved progression

`evidence/stage3-mission3-entry.json` records candidate
`d0e01274e8290ec8cd3f6ea818ffcedf48568c88d7b7be7e4754079b635b511b`
loading a private copy of the user's second save slot. The original Load Mission
screen shows LevelCompleted2. Read-only flight observations show selector2,
51 object records and70 events, matching M3. Actual3200×2000 RGB8/MSAA2 rendering
and isolated stereo PCM continued through the49-second action script (steering,
firing, pause/resume and camera/HUD actions). Frame22 was visually inspected.
The private compositor ended the run; normal Quit and objective completion were
not tested here. The preceding attempt exposed a stale CPU texture-address map;
the corrected map retains still-owned GPU images. Original saves were untouched.


## Historical native practice chooser — 2026-11-02

Superseded for campaign missions by the 2026-11-03 behavior below. Special missions
retain isolation; the older entry observations remain valid for their build.

[L level selection](DEBUG-TOOLS.md) exposes campaign IDs 1–35, training IDs
37–41 and secret IDs 42–47 through the original mission-loading path. It stages
the choice until New Mission, keeps the original mission-cheat progression guard
active during practice results and restores the previous selection/continuation
on return. ID 36 and attract-demo slots are excluded. This makes individual
levels accessible for testing; it does not upgrade the campaign acceptance
matrix above. Bounded Mission 2, Training 1 and Secret 6 entry observations are
recorded separately in [the feature evidence (reference)](HISTORICAL-REFERENCES.md#ref-706d2a877e95).

## Selected campaign progression — 2026-11-03

L/New Mission now commits campaign IDs 1–35 to both the original active selection
and continuation, clears only the selection cheat guard and releases native
preview ownership. Original successful completion advances, enables Save and
stores the completed mission; original load restores its successor. Mission 35
reaches ending marker 36. `[Debug] LevelSelection = false` only hides the chooser,
so disabling it does not remove progress or make existing saves dependent on it.
Training/secret IDs remain isolated and do not gain fictitious campaign successors.

`native-campaign-selection-original` executes seven pinned original code regions,
including 25 generated aliases: all 35 eligible success cases, 175 failed/guarded
cases, 35 mission-record/load/Continue roundtrips, and ending behavior. This is a
record-field and original-control-flow check, not full save-file I/O or mission
objective acceptance. `native-debug-tools` independently verifies disabled-chooser
ownership. See [DEBUG-TOOLS.md](DEBUG-TOOLS.md) and
[current evidence (reference)](HISTORICAL-REFERENCES.md#ref-4f0b5c624050). The campaign matrix
above is not promoted to fully played on the basis of these tests.
