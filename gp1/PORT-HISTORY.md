# G-Police: Recommissioned

Open **Options → Control Setup** for **Mouse and keyboard** and **Gamepad**. Each tab has a scrolling action list and a restore-defaults button. Debug tools start unbound. [Controls and device selection](docs/CONTROL-SETUP.md)

The default gamepad layout uses the right stick to look, bumpers to strafe and triggers to fire and cycle the selected weapon. Two original PlayStation layouts are also available. [Controller setup and bindings](docs/NATIVE-CONTROLLER.md)

The current Mint XFCE installation, Applications → Games shortcut, shared SSD checkout and rebuild instructions are in the [Mint handoff](docs/MINT-XFCE-20261107.md).

Full-density traffic rendering and vehicle shadow passes have been optimized on Mint. [4K preset and haze comparisons](docs/TRAFFIC-SHADOW-4K-20261108.md)

Graphics Setup now provides the expanded scrolling menu and named presets. See
[the graphics guide](docs/GRAPHICS-MENU.md) for the Medium profile, live switching,
INI compatibility, display recovery, Off/On V-Sync and gameplay-only FPS.
[Menu refinements](docs/GRAPHICS-MENU-REFINEMENT-20261107.md) restore the target
cursor, original colours, bounded arrows and single-click save/cancel.


G-Police: Recommissioned is the native Linux port of G-Police (1997). The game
window, launcher messages and application shortcut use this name. See
[project naming and compatibility](docs/PROJECT-NAME.md) for the retained file
paths, validation and recovery instructions.

The native renderer uses [player-centred draw distance and haze](docs/PLAYER-DISTANCE-20261107.md); turning no longer changes the radial fade assigned to a world surface.


Sound Setup uses the original **22,050 Hz** maximum/default for effects and
speech; music independently retains **44,100 Hz stereo**. See [audio rates and source channels](docs/AUDIO-SETTINGS.md).


The [cockpit completion](docs/COCKPIT-COMPLETION.md) fills the marked widescreen
gaps and keeps the preferred lower panels consistent during flight and pause,
without the former pink seams. It is enabled in the normal build.

The [CRT monitor presentation](docs/CRT-PRESENTATION.md) places pre-game menus
inside the supplied room/monitor, preserves high-resolution art under a 480-line
treatment, and zooms to height-fitted 4:3 FMVs. Gameplay bypasses these effects.
`[CRT] Enabled=false` disables the entire presentation on restart. The existing
FPS counter also appears at the top-right of the complete screen in menus.

**Current development baseline:** this native repository is the sole active
implementation. The former Wine/DLL mod and its normal C058 installation remain
read-only references; its separate C059/C060 shadow prototypes must be preserved,
not installed or removed as a side effect of native work.
[Native vehicle shadows](docs/SHADOWS.md) now use GPU stencil coverage to cast
dark silhouettes with hard edges
straight down from the player, allies, enemies and civilians. Eligible offscreen
vehicles also cast within the selected world draw distance. Explosion debris
uses each selected polygon and its tumbling pivot, rather than the complete
vehicle asset; see the [debris correction](docs/SHADOW-DEBRIS-20261103.md). Receiving geometry
includes roofs, inclined faces and other vehicle hulls; first-hit clipping is
limited to collected opaque surfaces. Assign **Toggle shadows** in Control Setup to switch the selected shadows off or on for the session. `[Shadows] Setting=0..5` chooses off, vanilla, player-only or broader
vehicle/debris coverage. `DrawDistancePercent=0..100` limits shadows relative to
the selected overall range, with a smooth fade for shorter ranges. The current
INI uses Setting=5 and 100%. `OpacityPercent=0..100` controls darkness and stays
at 70%. See [settings and validation](docs/SHADOW-SETTINGS-20261103.md). The current guide explains ownership, depth, CPU/GPU work, the exact flat-road
fast path and limits. [GPU implementation and measurements](docs/SHADOW-GPU-20261102.md)
document the new default; `GP_SHADOW_BACKEND=cpu` retains the comparison path.
The [2026-11-03 feather update](docs/SHADOW-FEATHER-20261103.md) keeps full
resolution and a 70% opaque centre. [Custom widths](docs/SHADOW-WIDTHS-20261103.md)
are selectable through `[Shadows] SoftnessPixels`: any whole number 0–512, with
0 selecting the normal hard edges. Parser, template and checked user file use 0;
positive widths remain experimental/debug only. Restart to apply a different value.
The [offscreen orientation correction](docs/SHADOW-ORIENTATION-20261103.md)
updates eligible hidden vehicles' animations without drawing their hidden meshes.
The [current feature comparison](docs/NATIVE-BASELINE.md) distinguishes native
implementation from bounded validation and open parity gaps. The original
Graphics Options menu exposes [Haze and Lensflare](docs/HAZE-LENSFLARE.md). Haze now uses
[world-anchored dome atmosphere](docs/WORLD-HAZE-20261106.md), including the
[building-top and banding correction](docs/WORLD-HAZE-20261106.md#building-tops-and-colour-bands--2026-11-07);
the native INI controls texture filtering and AA. The later [screen-edge correction](docs/EDGE-RENDERING-20261102.md)
fixes remaining native corner clamps and affine world texture mapping. The
current profile selects shadows, 2× MSAA, 4× AF and nearest texture sampling.
City performance remains scene-dependent; the previous throughput gains are
documented separately. The Stage 3 results below retain their historical hashes.
The local native asset view reads 39 verified original files from this port's
`local/oem-v1.19.2-game-data/`, so the former mod directory is not required at
runtime. Original media remains preserved independently.

The [anonymised conversation archives](docs/conversations/README.md) preserve
the visible project history and a readable decision trail without images or
personal system details.

**Stages 1 and 2 complete on the tested Linux host.** The native executable
launches the original PC game, supports the saved mod controls, and has completed
Mission 1 through normal gameplay without a crash. The completed campaign save
reloads into the Mission 2 briefing. The enemy-hit crash was traced to omitted
original callbacks and repaired; future crashes retain diagnostic logs.

A source-clean regeneration reproduced all 178 generated files and the prepared
snapshot; the fresh build passed all 18 host/component tests. This is a working
native restoration. Those 18 tests describe the historical Stage 1/2 baseline.
Stage 3 engineering is now signed off with direct GPU rendering and the chosen
enhancements: 85/85 host tests, 14 additional GPU fixtures, independent clean
regeneration and the final ordinary-launcher runtime checks passed. Full-campaign
testing, broader hardware/performance validation and Windows support remain
separate work. Windows is deferred beyond Stage 3. See
[stage acceptance](docs/STAGE-STATUS.md), [test evidence](docs/TESTING.md), and
[clean-build reproduction](docs/BUILD-REPRODUCIBILITY.md).

Supported input: original PC OEM v1.19.2, SHA-256
`7bfd6236c0f6fd04103b3f7d85427598a2a9cce2e67cb205bbc3beca4d099c25`.
This is an independent local Git repository with no remote. Original game and
restoration files remain read-only inputs.

## Stage 3 native renderer

SDL2 supplies windows, input and audio; OpenGL 3.3 core draws original game
geometry and materials directly. The guarded primitive inventory is 45/45.
Actual 3200×2000 full-colour gameplay with exact 2× MSAA has run on the current
Intel GPU through private native Wayland and X11 sessions. The original indexed
textures remain; the world output is no longer a software palette framebuffer.

Assign the weapons editor, mission selection, demo tools and camera shortcuts at the bottom of Control Setup. Recording begins in flight and finalises when the mission ends or changes. The playback browser requires the matching mission. [Developer screens](docs/DEBUG-TOOLS.md) · [Demo recording and transport](docs/DEMO-TOOLS.md)

Native ports include the saved flight controls, Q/E strafe, free camera, time-stop, HUD visibility, adjustable FOV, restored range/detail/dome behavior, high-resolution HUD/map/FPS,
filtering and AA, five supplied menu backgrounds, replacement loading artwork and original highlight pulse.
Loadout rotation now advances by elapsed time. Optional controller bindings,
resource overrides and enhanced vehicle shadows retain explicit settings.
Original billboard artwork and animation are retained; the optional Racc
replacement was removed on 2026-11-07.

The existing **G-Police: Recommissioned** shortcut now uses the native OpenGL renderer.
Campaign saves and existing control choices are preserved. Enhanced shadows
are enabled by the latest request; the modern gamepad layout is enabled and resource overrides are off. See [Stage 3 sign-off](docs/STAGE3-ACCEPTANCE.md) for exact
build identities, verification and rollback. Full campaign progression is reserved for user testing;
Windows implementation/testing and installers are deferred.

See [stage acceptance](docs/STAGE-STATUS.md),
[engine architecture](docs/ENGINE-ARCHITECTURE.md),
[native settings](docs/NATIVE-CONFIG.md), [renderer status](docs/NATIVE-RENDERER.md),
[restoration inventory](docs/RESTORATION-PORT-MATRIX.md),
[campaign compatibility](docs/CAMPAIGN-COMPATIBILITY.md) and
[Windows findings](docs/WINDOWS-PORT-NOTES.md).

## Build on the tested Linux host

Tested Ubuntu 26.04.1 x86-64, GCC 15.2, CMake 4.2.3. Requires Python with venv,
Git, C compiler/build tools and installed SDL2/SDL2_ttf runtime libraries.
Bootstrap downloads pinned Python/framework dependencies and extracts SDL headers
locally using the host's apt repository; it does not install system packages.
SDL development package versions therefore depend on the host repository.

Run from this directory, substituting your own original file/data paths:

```sh
sh scripts/bootstrap.sh
sh scripts/lift.sh /path/to/original/gpolice.exe
.venv/bin/python scripts/prepare.py /path/to/original/gpolice.exe local/original-v2.gpn
sh scripts/build.sh
python3 scripts/play_native.py --snapshot local/original-v2.gpn \
  --data /path/to/game-data --saves local/play-saves
```

Preparation refuses an existing output and rejects other executable hashes.
`bootstrap.sh` applies the checked-in pcrecomp patches, recognising already
applied patches through a pristine replay, and refuses unrelated local edits.
Lifting and the full build are substantial operations. Builds default to
RelWithDebInfo (optimization plus debug symbols); set GP_BUILD_TYPE=Debug for a
diagnostic build. GP_BUILD_JOBS controls compiler parallelism.
The native executable is `build/gpolice-native`. The user-started desktop launcher
opens a window with normal system audio and writes separate saves and logs under
local/. On this prepared checkout, `python3 scripts/play_native.py` uses the
verified local state and asset view. Add `--video wayland` or `--video x11` to
select a backend; `--check` validates without launching. The launcher and imported controls were used for the accepted visible
X11/Xwayland Mission 1 run. See [TESTING.md](docs/TESTING.md).
The separate bounded `scripts/run.py` headless runner is diagnostic only.

The runtime needs the private prepared `.gpn` state and the original installed
game assets, including RES.RDA/RDR/RDX, movie files and ten already-extracted .DA
WAV music tracks. Disc extraction into those tracks is an existing restoration
prerequisite, not supplied by this preparer. The Windows EXE is needed for lifting
and preparation only. Runtime executes generated C; no Wine/Proton/interpreter
executes the retained original instruction bytes. The snapshot does contain such
bytes as mixed code/data state; it is not a freely redistributable data file.

## Tests and limits

```sh
ctest --test-dir build --output-on-failure
.venv/bin/python tests/original_cpu_differential.py \
  --exe /path/to/original/gpolice.exe --out local/cpu-check
.venv/bin/python tests/backedge_yield.py --out local/thread-check --negative-controls
python3 scripts/verify_patches.py
```

The latest [receiver correction](docs/SHADOW-RECEIVERS-20261102.md) records
**97/97 passing CTests**, additional GPU checks and a bounded private traffic run.
The documentation audit confirmed 97 configured tests without rerunning gameplay.
The earlier 18-test Stage 2 and 85-test Stage 3 counts identify their historical
checkpoints. The expanded original-block differential suite passes
**272/272** with the x86 extended-precision backend, now integrated into the
regenerated whole-game build. The complete original string-search routine also
passes **54/54** cases at both O0/O2 following its overlap/fallthrough repair.
Unicorn supplies the reference for these bounded cases; it is not a physical-CPU
or whole-game verification. These comparisons do not measure gameplay performance;
see the dated [city performance](docs/VIDEO-AND-PERFORMANCE-20261102.md) and
[shadow optimization](docs/SHADOW-OPTIMIZATION-20261102.md) reports for their
separate measured scopes.

Use the headless runner for diagnostics. The visible X11 desktop mission passed; native Wayland desktop
pointer behavior and subjective audio fidelity still need broader checks. A dummy
backend does not establish functional audio output.
The direct executable accepts three paths: prepared state, game data and private
save directory, plus an optional native INI path. The executable normally reads `GPoliceNative.ini` beside itself; `--check-config PATH` validates it without running the game. GP_AUTOPLAY sends the real original startup Play command;
GP_HEADLESS avoids a display; GP_TRACE enables verbose interface tracing.

To create a fresh view containing only original assets (no EXE/DLL/installers):

```sh
python3 scripts/asset_view.py /path/to/game-data local/data-view
```

For a bounded private X11 probe, provide an existing Xvfb executable and a new
output directory. The original Escape-key intro skip is optional; `--debugger`
records a crash or interrupts a stall to record thread stacks. The probe
terminates its owned test processes at the end. Use
`--audio isolated` for project gameplay checks: it creates a private hardware-free
PipeWire server and records real stereo output without routing to speakers.
The tool's default dummy audio is only an API/CPU diagnostic and cannot establish
working sound; see [PRIVATE-AUDIO.md](docs/PRIVATE-AUDIO.md).
Use relative `move` and `button` actions for the original game's mouse cursor;
an absolute screen warp does not place that cursor at the specified point.

```sh
python3 scripts/probe_native.py local/original-v2.gpn local/data-view \
  --xvfb /path/to/Xvfb --output local/probe-new --seconds 10 --skip-intro \
  --audio isolated
```

## Layout and handover

- `src/`: handwritten native host, settings, input, camera, audio and renderer modules.
- `scripts/`, `tests/`, `patches/`: reproducible workflow and explicit fixes.
- `generated/`: original-derived C, local and ignored by Git.
- `local/`: snapshots, private saves, SDK, copied baseline prefix; ignored.
- `third_party/pcrecomp/`: pinned local framework, ignored; changes retained as patches.
- `third_party/smaa/`: pinned MIT shaders/lookup data and license, tracked with the native renderer.
- `evidence/`: logs and aggregate results; proprietary images/generated test code
  remain local and ignored. No original executable, snapshot or original game assets are committed.
- `assets/menus/`: the user-supplied restoration artwork and its source manifest; local-only source control.
- `alternative/`: retained recomp-kit experiments; no accepted alternative build.

Start with the [documentation index](docs/README.md), then the current feature
guide. [AGENTS.md](AGENTS.md) requires detailed, readable documentation with every
change; [the policy](docs/DOCUMENTATION.md) defines the completion review.
[DEVELOPMENT.md](docs/DEVELOPMENT.md) preserves the chronological findings,
failures and evidence. Its earlier plans are historical, not a current task list.
Read [LANGUAGE.md](docs/LANGUAGE.md) for the choice to retain generated C and
consider Rust only at well-defined handwritten interfaces. The
[Stage 3 plan](docs/STAGE3-PLAN.md) is a completed milestone's historical plan;
[Stage 4 preparation](docs/STAGE4-PREPARATION.md) records deferred work and
validation needs. [MOD-CONTROLS.md](docs/MOD-CONTROLS.md) describes the imported
flight profile; [PROTOTYPE-CONTROLS.md](docs/PROTOTYPE-CONTROLS.md) preserves the
original prototype bindings.

## Corrected initial-state extraction

The first prepared snapshot (`local/original.gpn`, SHA256 `049b8c33...`) is invalid:
Watcom records BSS allocation size in a raw-size field with a zero file pointer,
and the first preparer mistakenly copied executable bytes into BSS. Regenerate
with the current preparer into the new v2 filename above. Correct SHA256:
`26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64`.
The runner rejects the old snapshot; it is retained only as diagnostic evidence.

The accepted user test used the saved mod flight controls through `scripts/play_native.py`.
See [MOD-CONTROLS.md](docs/MOD-CONTROLS.md) for the layout, one-time import,
verification and remaining boundaries. Original mod files are not changed.

[Stage 1 / Stage 2 status and remaining work](docs/STAGE-STATUS.md).

The locally installed application-menu entry **G-Police: Recommissioned** starts the
native launcher with X11 presentation and your saved flight controls.

Civilian ship contact is controlled by `[Gameplay] CivilianShipCollisions`
(default true; restart to apply). See [ship collisions](docs/SHIP-COLLISIONS.md)
for the reused response, health rules and validation limits.

The reviewed [phosphor HUD](docs/HUD-PHOSPHOR.md) replaces the selected HUD textures and treats the original reticle/bar locally. The cockpit and excluded target symbols remain unchanged; the guide documents disabling or restoring the previous HUD.

Selective bloom covers reviewed effects, lights, billboards, windows and all four dome grids, including plain streetlamp bulbs, with a weaker separate HUD/menu halo. Assign **Toggle bloom** in Control Setup to switch the effect during play. INI Strength accepts 0–100 (default 35). [Settings and implementation](docs/SELECTIVE-BLOOM.md) · [Reverted 4K bloom experiment and comparison](docs/BLOOM-PERFORMANCE-20261108.md)
