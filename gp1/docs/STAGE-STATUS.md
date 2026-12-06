# Native recompilation stage status — 2026-11-02

**Naming update — 2026-11-07:** the application shortcut is now **G-Police: Recommissioned**.
Older G-Police Recomp references below describe their recorded checkpoint;
see [current project naming](PROJECT-NAME.md).

**Current direction after Stage 3 sign-off:** `native-recomp/` is the sole active
development baseline. The old Wine/DLL mod is preserved read-only as a reference;
its C058 installation and isolated C059/C060 candidates are not the active
native runtime. [Player and other-vehicle shadows](SHADOWS.md) are implemented and enabled by request; the latest receiver correction records 97 passing CTests with bounded GPU/private-gameplay checks.
The original Graphics Options [Haze/Lensflare rows are restored](HAZE-LENSFLARE.md);
Filtering and Anti-Aliasing remain INI-controlled. The [edge correction](EDGE-RENDERING-20261102.md) fixes native
corner clamps and affine world textures after the earlier city throughput work. The stage
acceptance and build identities below describe the specific dated test, not
unqualified acceptance of later changes. See [current comparison](NATIVE-BASELINE.md).

## Stage 1: complete

The practical investigation and source/build handoff are complete. They identify
OEM v1.19.2 and its exact hash, host/toolchain, Watcom executable and register ABI,
imports, renderer, audio, input, file/disc requirements and mission-loading path.
Ghidra/REA and original-byte analysis support the findings. Framework research
included pcrecomp and alternatives, with the PS1 work retained as a separate
reference rather than assumed portable. Full translation, linking,
original-instruction differential tests and native gameplay experiments establish
feasibility. See DEVELOPMENT.md N001 onward and the subsystem reports.

The final source snapshot passed a complete clean regeneration and build on
2026-11-01. A fresh pinned framework clone, replayed patches and empty generation
and build directories reproduced all 178 generated files exactly and the expected
prepared-snapshot hash. The fresh native build passed all 18 CTests, with no
source or framework drift during the experiment. The accepted native build and
clean output identities are recorded in the
[clean-build summary (reference)](HISTORICAL-REFERENCES.md#ref-f6dabd5b5e2b); the
[reproduction procedure and detailed evidence](BUILD-REPRODUCIBILITY.md) explain
the source manifest and retained private experiment.

This verifies a same-host source-clean build. It does not establish a fresh-machine
installation, a hermetic toolchain or bit-identical executable output across
build directories or toolchains. Unknown function boundaries and unexecuted
instruction sites remain explicit coverage limits. Stage 2 gameplay acceptance
is separate from this completed investigation and build handoff.

## Stage 2: complete on the current Linux host

The repaired build `c17bff62884e3097636f5a98ca45c68df96099fe8d1698d9b830efe269cb935a`
completed Mission 1 on the visible X11/Xwayland desktop. The user handed over a
paused enemy encounter; ordinary keyboard/mouse fire destroyed the enemy and
opened the next gate. After assisted navigation to the cargo area, the user
completed the scans and final combat, then explicitly confirmed completion,
no crash and a saved game. No mission variables or guest memory were written by
the test tools. Read-only samples independently show both primary objectives
completed and the original mission-accomplished flag set.

| Requirement | Accepted evidence |
| --- | --- |
| Native Linux launch | Native x86-64 ELF runs generated C with original assets; no Wine/Proton or Windows EXE execution at runtime |
| Original menus/assets | Startup, menus, movies, briefing, loadout, campaign save selection and Mission 2 briefing |
| Rendering | Mission 1 city, aircraft, cockpit, HUD, gates and route rendered sufficiently for the complete mission |
| Flight/input | Imported saved mod keyboard/mouse controls used on the visible desktop; ordinary flight, aiming, scanning and pause/resume |
| Physics/collision | Flight, contacts, blocking, gate travel, enemy damage/destruction and survival through mission completion |
| Essential logic | First enemy kill opens gate; cargo scan; suspect scan chain; final armed suspect destroyed; completed mask 0x3 and mission accomplishment |
| Functional audio | Real stereo menu/movie/mission PCM on isolated sink, plus normal system audio in the accepted user run; one nonfatal transition issue retained below |
| Persistence/lifecycle | New 919-byte campaign save independently copied and loaded through original Load Mission menu into Mission 2 briefing, then normal menu exit with code 0 |
| Diagnostics/build | Both actual crashes identified; original callbacks restored; crash reports retained; 18/18 CTests and source-clean regeneration/build pass |

The save screen reports Level Completed 1, Objectives Achieved 2/3, six enemy kills,
zero civilian kills and 84% hit ratio. Both primary objectives were achieved;
the optional Epsilon objective was not completed. This does not prevent the
original mission success and next-mission progression. See
[completion evidence (reference)](HISTORICAL-REFERENCES.md#ref-28e1daa3154e) and [TESTING.md](TESTING.md).

## Stage 3: Linux engineering complete

Signed off on 2026-11-02. The existing G-Police Recomp shortcut now uses the
direct SDL2/OpenGL 3.3 core backend with the chosen native enhancements.
All 45 guarded primitive entries are implemented. The world renders directly
into RGB8 at the selected 3200×2000 with exact 2× MSAA, without Wine,
DirectDraw/Direct3D wrappers or a converted software world framebuffer.
Original indexed textures and movie formats remain preserved game data.

Native settings include the chosen keyboard/mouse controls, Q/E strafe,
camera/FOV/HUD/map/FPS, range/detail/dome behavior, filtering, supplied menu art
and original pulse. Loadout rotation uses elapsed time. Optional controller,
resource overrides and C060 shadows remain disabled by default.

Final executable `182e31e1` passed 85/85 host tests without skips and 14 additional
Intel GPU fixtures. Independent clean regeneration reproduces all 178 generated
files and the snapshot, builds all targets, and passes 82 tests with three
expected dummy-display GPU skips and zero failures. The final ordinary-launcher
run enters Mission 1, returns to the campaign menu and quits normally with no
crash. The original loadout-back failure sequence also passes. Earlier native
X11/Wayland repeated-load evidence remains recorded with its own build identity.

Campaign save, preferences, snapshot and shortcut hashes are preserved. See
[STAGE3-ACCEPTANCE.md](STAGE3-ACCEPTANCE.md) for exact identities, evidence,
limitations and rollback. M1 completion is accepted historically; the user
completed M2 and saved on the preceding build. Copied-save M3 entry and bounded
flight are verified, not M3 completion. Full campaign progression belongs to
the user's testing. Windows implementation/testing remain deferred with port
notes maintained. Physical controller use and broader hardware/performance
validation retain their stated boundaries; no universal performance claim is made.

Persistent in-mission save states are a separate proposal in STAGE3-PLAN.md.
The prepared `.gpn` is startup state, not an arbitrary gameplay checkpoint.
