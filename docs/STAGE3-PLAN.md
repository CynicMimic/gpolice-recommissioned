# Engineering plan after the playable prototype

**Historical Stage 3 plan.** The numbered work sequence below was written
before native renderer completion; it is not an outstanding checklist. Current
native status and later user reports are in [NATIVE-BASELINE.md](NATIVE-BASELINE.md)
and the latest DEVELOPMENT.md entries. The former Wine/DLL mod remains read-only
reference material; native is the sole active development baseline.

Stages 1 and 2 are accepted on the current Linux host: Mission 1 completed
without a crash, the user saved the result, and a separate copy reloads into
Mission 2 briefing. The source-clean build and all 18 CTests pass. Preserve this
accepted build and its evidence while extending coverage; see STAGE-STATUS.md.

## Stage 3 scope and current implementation order

The 2026-11-01 brief requires a native Linux game with the user's existing
restoration enhancements. Windows execution/builds/installers are deferred;
record transferable findings in WINDOWS-PORT-NOTES.md only. The accepted Stage 2
commit is tagged `stage2-accepted-20261101`; its executable and prepared state are
preserved in `local/stage3/baseline-17233dc/`. Do not infer Stage 3 acceptance from
the preserved Mission 1 result.

1. Recreate directory settings natively and preserve the actual current choices.
   NATIVE-CONFIG.md and RESTORATION-PORT-MATRIX.md identify active versus pending
   settings, old wrapper dependencies retired, artwork provenance, independent
   original graphics profiles, and later edits that must survive migration.
2. Restore the original music time-format contract, then port camera/HUD/FOV,
   complete world-distance/detail selection, and keyboard/Mouse settings using
   explicit source-level native boundaries. Every generated hook must be checked
   against the supported original and reproducible after a clean lift.
3. Complete the direct native graphics backend: original engine geometry and
   materials, texture/palette lifetime, fog/lighting/blend fidelity, original and
   enhanced modes, actual chosen resolution/aspect/MSAA/filtering, original
   supplied frontend artwork and its pulse, high-resolution map/text and movies.
   A modern renderer test scene is not a playable-game renderer acceptance.
4. Prepare instrumented builds and record the campaign compatibility matrix in
   CAMPAIGN-COMPATIBILITY.md. The user will test campaign progression. Engineering
   may run bounded private launch, input, combat and lifecycle checks to diagnose
   issues, but resource/script inventory and short flights remain structural or
   regression evidence, not mission completion. Record the user's observed
   mission starts, weapons/enemies, scripted transitions, objectives,
   success/failure, saves and progression separately when reported.
5. Validate native Linux X11/Wayland input, focus, fullscreen, timing, physics,
   AI, audio transitions, repeated loads and long-run resources. Add native
   controller/rebinding support from the brief. Keep diagnostic and runtime
   errors explicit; no compatibility-layer success stubs.
6. Profile optimized and accepted builds before changing game pacing. Native
   memory logging samples the running process directly. FPS overlays must count
   actual completed presentations and must not disguise repeated old frames.

Stage3 engineering was completed and signed off on 2026-11-02; see
STAGE3-ACCEPTANCE.md for the final backend, enhancement and runtime evidence. Full campaign progression is reserved for the user
and is recorded separately from the engineering handoff. Per-feature native C tests are necessary but do
not replace actual image/input/audio/gameplay evidence. The user subsequently reported Mission2 completed and saved on the preceding
reference build; the direct renderer has bounded flight checks, not a new
Mission2 completion claim. Debug checkpoint feasibility remains documented below and is
not an implemented persistent save-state feature.

## Preserve a reproducible behavioral reference

Freeze the accepted original EXE hash, generated-source manifest, snapshot hash,
patch order, compiler options and test evidence. Keep the original PC behavior
as the baseline before changing timing, graphics, controls or data formats.
Retain short deterministic input sequences for menus, mission start, pause,
combat, objective changes and exit. Record guest state and captures; avoid tests
that only count input events or successful API calls.

## Maintain the recompiler and host separately

Keep generated routines reproducible from a user-supplied original executable.
Keep compatibility code and finite native replacements in src/, and record
original addresses, calling convention, state ownership and differential checks
for every replacement. Promote general CPU, scheduler, COM and filesystem fixes
into reviewed upstream changes when publishing is separately authorized. Pin and
revalidate an upstream revision before removing a local patch.

Treat unsupported instructions, dispatch targets and unexpected mutable-code
templates as explicit failures. Add support from a captured original case;
never turn an unknown operation into a successful no-op to advance a menu.
Expand CPU tests when a new executed instruction family or compiler edge case
appears, rather than inferring whole-program correctness from the current suites.

## Establish the portable host boundary

The translated game and handwritten SDL adapters can remain shared C. The
current HLE host uses POSIX memory mapping, threading and filesystem operations;
record these interfaces for a possible later Windows build. Windows implementation is outside this stage. Preserve
32-bit guest address arithmetic and separate guest handles from host pointers.
Use a Windows virtual-memory backend, tested thread/event semantics and a private
save-directory implementation with the same behavior as Linux.

Keep x87 precision, rounding and exception limits explicit. The present hardware
extended-precision path is verified on this x86-64 GCC host, not on MSVC or ARM.
Choose and test a matching backend per compiler/architecture before advertising
support. A future Rust host component can sit behind a stable C interface after
these contracts are known; a whole translated-game rewrite is unnecessary.

## Profile the accepted game before optimizing it

Compare an optimized native build with the verified debug build using identical
gameplay input and state checks. Measure frame-time distribution, process memory,
resource loading, audio queue latency and long-run stability. Separate submitted
frames from actual display refresh. Prioritize observed hot loops or allocation
growth; preserve original physics and mission timing while improving host work.

## Package a user-supplied-data workflow

An eventual installer should identify the supported original release, prepare
private state, locate or extract its assets and audio tracks, then run a short
validation. Keep original content out of the source distribution. Use relative
data/save paths, separate user configuration from immutable assets, and refuse
silent overwrites. A later Windows port should share versioned native host contracts
and data requirements, with platform launchers and acceptance results recorded
separately. Installers and publication remain future work.


## Debug checkpoints for repeatable bug handovers

The user asked about saving an exact gameplay testpoint. Keeping the same native
session paused is immediately usable and was used for the enemy-hit regression.
A persistent save state is a separate feature; the existing .gpn is startup state
only. Guest memory/registers alone cannot restore the native C continuation,
allocator metadata, host threads/TLS, handles/file offsets, timers, SDL resources,
audio and control state. Generated calls use native C calls and placeholder guest
return markers, so an arbitrary mid-function memory image is not restartable.

Start with an exact-build, Mission-1-only checkpoint at an audited safe update
boundary. Establish how execution returns to that boundary and how host resources
are reconstructed before designing the versioned snapshot. Reject mismatched
builds/assets. Verify repeated enemy impacts, timers, RNG/AI, objectives, audio
and subsequent saving against the un-restored session. Do not promise portable
or arbitrary-instruction save states before this experiment passes. The source-
grounded feasibility note is local/combat-crash/save-state-assessment.txt. No
persistent gameplay checkpoint implementation is part of this crash repair.
