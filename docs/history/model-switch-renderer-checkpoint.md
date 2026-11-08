# G-Police Stage 3 — paused handoff, 2026-11-01

**Historical checkpoint:** the user resumed development later on 2026-11-01
and assigned campaign progression testing to themselves. The pause instruction
below describes the state at handoff and is no longer active. For newer work,
read DEVELOPMENT.md N023 and NATIVE-MATERIAL-STATE-TRACE.md.

**PAUSED at the user's explicit request to switch model. Do not build, launch,
test, monitor, or continue development until the user resumes.** All workers
are stopped and owned test processes are cleaned up. This document records
work already done; its next steps are not permission to resume by themselves.

## Start here when the user resumes

Repository:
`$HISTORICAL_CHECKOUT`

1. Read this document, `docs/DEVELOPMENT.md` N019–N022, and
   `evidence/stage3-pause-20261101.json`.
2. Read `docs/STAGE3-PLAN.md`, `docs/STAGE-STATUS.md`,
   `docs/ENGINE-ARCHITECTURE.md`, `docs/RESTORATION-PORT-MATRIX.md`,
   `docs/CAMPAIGN-COMPATIBILITY.md`, and the relevant feature documents.
3. Inspect Git status/history and the pause manifest before changing anything.
   This handoff commit includes deliberately unfinished work. Do not equate a
   clean working tree with a fully validated build.

The full Stage 3 request is in:
`a private historical attachment`.

The latest progress estimate given to the user was **40% of the full Stage 3
prompt**, including prior enhancements. This is an engineering estimate, not
a measured percentage or a count of completed renderer callbacks.

## User requirements and boundaries

- Finish a native Linux version incorporating the user's previous controls,
  enhancements and directory INI. No Wine/Proton, graphics API wrapper,
  DirectX command conversion, software-world upload masquerading as native
  GPU rendering, or cosmetic render hacks.
- Preserve original game behavior; use targeted native replacements alongside
  recompiled original logic. Do not rewrite working systems for appearance.
- Windows is deferred. Record transferable findings in
  `docs/WINDOWS-PORT-NOTES.md`; do not start a Windows port or installer.
- Protect the original mod installation, media, saves and synced `sources/`.
  The old mod repository and `sources/` are read-only references.
- Local-only Git. Do not publish, add a remote, or create a separate task.
- Private tests use an owned off-screen display and copied saves/settings.
  Never touch the user's live game, desktop display or system audio. Dummy
  audio proves no audio functionality; use the existing hardware-free private
  audio helper for actual audio checks. No new tests while paused.
- The user can perform progression tests when there is a concrete playable
  candidate. Do not claim complete campaign coverage from Mission 1.
- Relevant skills: `$SKILLS/g-police/SKILL.md` and
  `$SKILLS/reverse-engineer-anything/SKILL.md`.
  REA's staged investigation explicitly permits independent parallel workers.
  A prior external binary-upload route was denied; do not retry it. Local
  generated source/original-function oracles already supply useful evidence.

## API and architecture

The program is native Linux x86-64 **C**, using **SDL2** for windows, input and
audio, and **OpenGL 3.3 core** for the developing direct graphics backend.
There is no Rust rewrite. Actual private GL fixtures use Mesa 4.5 core llvmpipe;
that is software-driver correctness evidence, not hardware performance proof.

The normal application shortcut, **G-Police Recomp**, still selects the tested
native reference backend: the original software renderer compiled for Linux.
The direct OpenGL backend remains diagnostic-only and explicitly aborts at
unsupported operations. The normal launcher removes the diagnostic override.
Do not quietly promote it or imply complete GPU gameplay.

Original gameplay/AI/collision/mission/save code lives in `generated/` and is
compiled C, with native implementations of the OS-facing contracts. Generated
integration must remain reproducible through hash-guarded scripts; do not make
a hand-edit to generated C the only fix. The runtime consumes a prepared `.gpn`
and original assets, not a running Windows executable.

## Checkpoints — keep these distinct

| Checkpoint | Actual evidence |
|---|---|
| Stage 2 `17233dc2108b3098ad2db22806a0b2d934c898fb`, tag `stage2-accepted-20261101` | User completed Mission 1 without the former combat crash and saved; progression/reload and exit recorded in acceptance documents |
| Stage 3 `0eb374b` | Recoverable checkpoint with 240 frozen build inputs, 178 exactly matching regenerated files and prepared snapshot, fresh 47-test pass, no source/framework drift |
| Build 11 | 48 tests; actual native OpenGL main menu and Mission 1 briefing with selected replacement artwork, then explicit unsupported `496530`; no native GPU mission acceptance |
| Build 13 | 49 tests; includes the six new polygon variants and their per-object view refresh; **not launched as a game** |
| Paused source | Newer than build 13: another bridge refresh and unintegrated auxiliary prototypes remain; detailed below |

Build 13 is preserved at
`local/stage3/paused-20261101/gpolice-native-build13` and currently also at
`build/gpolice-native`.

SHA-256:
`97e84f84347db802361156becca8dc4910fda7a59460c20af8c41916827836c8`.

Its completed test log is `local/stage3/build13.log` (49/49 pass). A 227-file
source hash manifest is retained at
`local/stage3/paused-20261101/source-sha256.json`; this describes the frozen
source, including changes newer than that ELF, not its exact build inputs.

The last clean-reproduction report remains
`evidence/clean-build-stage3.json` for `0eb374b`. No later source-clean rebuild
has been claimed. Do not reset to that commit destructively; all later work is
preserved in the handoff commit and local evidence.

## Already implemented and verified, with limits

- Native directory INI and one-time migration from actual mod preferences,
  preserving later edits and separate original profiles. The original CFG
  remains authoritative where appropriate. See `NATIVE-CONFIG.md` and
  `CONFIG-PERSISTENCE.md`.
- Imported controls, original Mouse editor OK/Cancel/Defaults/persistence,
  button binding and selected real flight checks. Detached F8 camera,
  pause-aware F9 HUD, keypad FOV, full detail and bounded world-range changes.
- Native music transition fix, crash logging, input-owner teardown fix and
  movie-close cancellation/cleanup. Actual movie WM_DELETE_WINDOW exits 0 in
  both renderers. Native movie test displayed 173 frames and recorded nonzero
  stereo audio on the isolated sink. Full natural completion/A–V sync remains
  unverified.
- Resource reader, owned texture leases/cache, original palettes/images,
  native lines/sprites/text/artwork/movie output, projection and selected UI
  primitives. See the feature documents for bounded original-code and GL tests.
- Reference-renderer Mission 2 flight/camera/input checks, including a normal
  close. These do not constitute Mission 2 completion. Full-campaign testing
  remains outstanding.

Chosen settings are already recorded in `config/GPoliceNative.ini` and the
actual `build/GPoliceNative.ini`: 3200×2000, 16:10 Hor+, full detail/civilian
range, MSAA 2, crisp anisotropic filtering, HUD/map scaling, original pulse,
supplied menu artwork, 4:3 movies, mouse/keyboard choices and camera tools.
Their presence in the file does not prove every graphics-dependent enhancement
is working. Current diagnostic session game dimensions remain `{0,0}` (original
request); actual native high-resolution gameplay is still pending. Exact 2×
MSAA is rejected by this Mesa fixture, with no silent fallback; private game
test copies use `ModernAA=off`.

## Most recent completed graphics work

### Tinted menu sprite `49E480`

Files: `src/render/engine_tinted_sprite.c/.h`, addition in `engine_bridge.c`,
`tests/native_tinted_sprite*`, `docs/NATIVE-TINTED-SPRITE.md`.

The original-function comparison passes 16,384 cases covering all 256 original
flag bytes. Optimized and ASan/UBSan unit/adapter tests pass; private pixel
fixtures pass at 0/4 samples. Correctly preserves early clipping and the keyed
alpha re-enable rule. Hook consumes `esp += 32` (RET28 plus return address).
Integrated and reached in actual boot 11.

`local/stage3/native-session-boot11` captures actual menu and briefing artwork;
the process explicitly stops at `496530` after 9.538 seconds, no forced cleanup
or X errors. Build 11 hash:
`5d97647f7365165d5d2dc39d4bbf7ee6235b7255d0d92006edafc16210de357a`.

An initial suspicion that fonts were reflected was **not confirmed** against
the original software renderer. Shared title silhouette IoU was 0.893 in the
same orientation, versus 0.391 horizontal and 0.482 vertical reflection.
The original font is highly stylized. **Do not apply a cosmetic flip.** Evidence:
`local/stage3/next-font/comparison.json`, `reference-font11b/frame-4.png` and
`frame-8.png`. Reference run exited 0 through actual window-close. Different
screen states mean this is orientation evidence, not full pixel parity.

### Six nontextured polygon variants

Files: `src/render/engine_polygon_variants.c/.h`,
`tests/native_polygon_fixture.h`, `native_polygon_variants.c`,
`native_polygon_original.py`, `native_polygon_pixels.c`, and
`docs/NATIVE-POLYGON-VARIANTS.md`.

- `496530/4968AC`: indexed geometry with uniform palette lighting.
- `497368/49777C`: indexed per-vertex lighting, original 32-vertex cap.
- `497BAC/497FD4`: linked clipped edges with intensity at attribute+8.

Second entry in each pair uses material opacity. All hooks call
`gp_native_polygon_variant_entry(entry,eax)` and consume `esp += 4`.
Original oracle: 24,576 cases and 603,614 vertices pass in normal and sanitized
modes. Native module has full sanitizer checks; alignment instrumentation is
excluded only for original packed x86 loads in the isolated oracle. Unit and
private 0/4-sample GL checks pass. Reports live in
`local/stage3/polygon-variants/` and `local/native-polygon-pixels-final/`.

The adapter refreshes original `588AFC/588B00` dimensions,
`5429D0/5429D4` origin and `53E010` depth bias for every draw. Original `48DFA9`
restores depth bias per queued object; caching it only at frame begin is wrong.
Build 13 includes this correction. Historical diffuse-colour interpolation
across original devices is still unverified; no shared shader change was made.

The guarded manifest now lists **32 implemented / 13 unsupported** primitive
or image entries, including the original intentional no-op. This is source
coverage, not 32 validated gameplay paths. Integration/idempotence test passed
for these hooks before build 12/13.

## Unfinished changes frozen at pause

### A. Existing flat/textured bridge refresh — source newer than ELF

`engine_bridge.c` now applies the per-draw dimensions/origin/depth-bias refresh
to existing flat/textured adapters too. `tests/native_engine_view.c` verifies
all four affected routes after changing scene globals within a frame.

Only its standalone optimized test ran and passed. **It is not registered in
CMake, and sanitizer/full-build/game verification is pending.** The source
mtime is later than the build's bridge object. Do not report build 13 as testing
this final source. Keep the frame-owned near/far domain unchanged.

### B. Auxiliary primitives — implemented prototype, not integrated

Files: `src/render/engine_aux_primitives.c/.h` and
`tests/native_render_aux_original.py`.

- `49EFC8`: arbitrary four-point untextured quad. First vertex alone receives
  its original packed colour/alpha; other vertices are zero. Hook cleanup 16.
- `4A00CC`: clipped two-colour RGB6 gradient rectangle with orientation and
  alpha. Hook cleanup 36.
- Proposed hook: `gp_native_aux_primitive_entry(entry,eax,edx,ebx,ecx,esp)`.
  Adapter already lives in that module; no extra bridge needed.

Optimized original comparison passed **131,072 cases**. **Sanitized acceptance
did not pass**: `local/stage3/aux-original-sanitized.json` misleadingly contains
`passed:true`, because UBSan misaligned uint64 loads in the original fixture
were nonfatal. Preserve the raw result but do not trust that field. On resume,
fix the original fixture's alignment-safe reads, use fail-fast sanitizer options
and rerun. Do not disable all sanitizer checks to obtain a green result.

No separate auxiliary unit/pixel tests, docs, curated evidence, CMake/manifest
or generated integration are completed. `49FA10` remains unsupported: its
three-vertex primitive inherits prior texture/material state, unlike the two
explicitly untextured routines. No caller was found through its callback slot
in the bounded generated corpus; that does not prove it is unreachable.

### C. Four textured variants — research only

Research extracts are in `local/stage3/next-textured-variants/`.
No `engine_textured_variants` module or new material API exists.

- `499138/499608`: indexed geometry, per-corner uint16 UVs, uniform RGB globals,
  opaque/alpha variants, with explicit viewport clamps. Not Gouraud textures.
- `49B5E4/49B5F4`: fullbright wrappers around `49BC80`, no equivalent XY clamp.
- TEX `0x200` selects standard alpha blending; `0x400` selects ONE/ONE additive
  behavior on capable original hardware; `0x800` controls depth writes
  independently. Registration at `4A1D9F..4A1DB9` maps these into image flags.
- Existing `GP_RENDER_ADDITIVE` uses SRC_ALPHA/ONE and current blended classes
  always disable depth writes. They cannot directly express all these states.
- `499608` with general opacity disabled can preserve previous blend state.
  Reconstruct that state contract; do not assume opaque or guess the last
  texture. A narrow explicit native material API was proposed but not implemented
  before pause.

## Suggested next work, only after user resumes

1. Verify the frozen state and integrate/test the pending per-draw bridge unit.
   Rebuild and run required tests for the source newer than build 13.
2. Run a new private actual native boot. Last runtime blocker `496530` is now
   implemented, but no actual boot has tested this six-entry integration.
3. Finish auxiliary tests and integration, and reconstruct textured material
   semantics before introducing the smallest sufficient native renderer API.
4. Follow actual failures through remaining sprite/quad/horizon/material paths.
   Do not replace explicit failures with success stubs or legacy fallback.
5. Once gameplay renders, implement/validate the selected resolution, filtering,
   AA, HUD/map/FPS, restoration assets and remaining approved shadow/panel work.
   Then exercise combat, warp, mission completion/reload, resource transitions,
   audio/movies and broader campaign cases. Keep the mission matrix honest.
6. Preserve meaningful Git checkpoints. Do a new clean reproduction at a
   substantial stable checkpoint; the existing 47-test report must stay tied
   to its old inputs. Later Linux hardware/Wayland/fullscreen acceptance and
   broad campaign testing remain required before declaring Stage 3 complete.

## Paths, identities and private probe recipe

Original mod root (read-only):
`$HISTORICAL_CHECKOUT`

Original OEM input: `baselines/oem-v1.19.2/original-install/gpolice.exe` beneath
that root; SHA-256
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.

Private Xvfb: `tools/xvfb/root/usr/bin/Xvfb` beneath that same original root.

From the native repository, normal build is `scripts/build.sh`. Before a new
build, integrate any new entries with `scripts/integrate_native_render.py`
using the pinned OEM input; test guards with `tests/native_render_integration.py`.
Use `.venv/bin/python` for scripts requiring project Python dependencies.

The maintained private probe is `scripts/probe_native.py` with
`local/original-v2.gpn`, `local/data-view-v2`, an explicit private Xvfb,
unique `--output`, copied `--seed-saves local/stage3/world-seed`, and
`--audio dummy` or verified `--audio isolated`. For the direct renderer set
`GP_NATIVE_RENDER_DIAGNOSTIC=1` and point `GP_NATIVE_CONFIG` at
`local/stage3/native-session-test.ini`. Always redirect its large console JSON
to a log. Use `--close-at` for real WM_DELETE_WINDOW; record forced cleanup
separately. The previous scripted load actions extend through 12.12 seconds,
so the probe duration must exceed that. Script timing can enter New Mission
instead of Load Mission; identify the actual screen/state, not the intended
action filename. Read-only campaign classifier is `scripts/audit_campaign.py`.

All paths under `local/` are preserved local evidence and generally ignored by
Git. Do not delete them when switching model or starting a fresh worktree.

User files checked intact at pause:

| File | SHA-256 |
|---|---|
| `build/GPoliceNative.ini` | `2f9477ad4715c08c8d28b732cbe6c9dfb68347b0f0b1b9e4b6f7e4aef86ff3c1` |
| `local/play-saves/gpolice.sav` | `16461540e005ea853decceee39d377859ea265d09a576929d030669cf0e91333` |
| `local/original-v2.gpn` | `26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64` |

The existing shortcut and reference renderer are unchanged. No original mod
files, synced sources, user saves or user INI were changed for this handoff.
