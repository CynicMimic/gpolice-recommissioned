# Deferred Windows port: findings only

**1 January 2027.** G-Police now runs on Windows: [guide](WINDOWS.md), [build](../../docs/WINDOWS-BUILD.md). The notes below are from before the port.

The new [Control Setup](CONTROL-SETUP.md) reads SDL mouse button IDs, precise wheel events, semantic game-controller positions, and raw joystick axes, hats and buttons. The saved device selector uses SDL GUID and connection order among identical devices. A Windows build needs target-driver checks for mouse side buttons, differently reported controller GUIDs, hotplug, focus recovery and pointer scaling across both menu styles.

Controller layouts use the SDL2 GameController API and platform-tagged [controller mappings](NATIVE-CONTROLLER.md). The release and physical-device tests ran on Mint X11. Windows device enumeration, mappings and hotplug need target-host validation.

## Graphics menu and FPS update — 2026-11-07

The graphics UI uses SDL2/SDL_ttf, the existing native OpenGL context and
completed-frame callbacks. Its font source assets are bundled locally. Display
mode enumeration, fullscreen changes, swap interval, controller delivery and
focus recovery require Windows tests; Linux private-display results are not
Windows acceptance. Persistence and first-run creation still use POSIX file
locking, atomic rename, directory sync and exclusive creation and need the
existing platform abstraction work. FPS uses drawable pixels so HiDPI scaling
must be tested with Windows drawable/logical size reporting. No triple-buffer
mode is implemented. Racc and its INI section have been removed.


## Distance update — 2026-11-07

The [player-centred distance change](PLAYER-DISTANCE-20261107.md) uses the existing
checked guest-memory adapter and OpenGL 3.3 shader/replay path. It adds no Linux
system calls to runtime rendering; Windows execution remains unverified. Preserve
raw-world versus projected-depth units and the world-only fade ownership when porting.

## Resource recycling and crash diagnostics — 2026-11-07

Resource-copy recycling uses portable fixed-width C and retains existing lease contracts. Diagnostic publication requires lock-free C integer atomics. Monotonic timestamps and fatal-signal reporting currently use POSIX/Linux; a Windows host needs its own timing and exception reporting binding. Linux success does not establish Windows acceptance. See [the detailed repair guide](MENU-RETURN-CRASH-20261107.md).

## Extreme and gamma selection portability — 2026-11-07

The Extreme repair changes one portable capability field in the native session;
it does not query platform VRAM or introduce a DirectX dependency. Gamma/bloom
identity uses generated fixed-width C data and a bounded binary search. Its
Python generator invokes the development C compiler only during generation.
Linux tests do not establish Windows build, toolchain or graphics acceptance.
See [the current graphics guide](GRAPHICS-OPTIONS.md).


## World haze — 2026-11-06

The current atmosphere uses OpenGL 3.3 invariant vertex positions, depth-equal
coverage replay, ordinary MSAA and stencil. The former sample-shading extension
and multisample depth-reading requirements have been removed from haze. A
Windows port must verify exact depth reproduction, cutout holes, stencil state
restoration and transparent/bloom ordering on its drivers. Checked original
scene and polygon reads retain fixed-width types. Include the guarded haze
source integration when generating a future build. Linux results do not
establish Windows support or packaging; see [the guide](WORLD-HAZE-20261106.md).

The November 7 dither uses ordinary GLSL 330 arithmetic and premultiplied blend
factors. Preserve camera-projected fade units and the preparation hook before
recursive dome rendering. No Windows runtime validation is implied by Linux
pixel, integration or gameplay checks.

## Full native integration findings

The current Linux direct path owns all45 primitive entry families, ordered
material state and texture registration identities. Use the source-backed
logical tracker rather than querying legacy-device defaults in a new backend.
Flat shading selects the first vertex; affine and perspective UV interpolation
are distinct material choices. Colour-key discard precedes vertex-alpha
modulation. Original indexed textures remain unchanged while framebuffer colour
is full RGB8. Zero-height scaled HUD rectangles are original no-draw cases.

Generated C calls use `RECOMP_RETADDR`, a placeholder rather than the actual
original return address. A native hook that needs callsite context must receive
an explicit checked source-site discriminator. Mission dimension selection now
uses46A1B6 (five lifted copies) and46A349, preserving the separate640×480
frontend setup. This rule also applies to future save-state/debugger designs.

SMAA is implemented with pinned upstream MIT shaders/lookup data and three owned
OpenGL passes. Retain those license files in any later source/package release.
Menus bypass gameplay AA; cached menus compare exact ordered native commands
and flush deferred draws before texture mutation. Driver sample allocation must
be checked exactly: Intel supports the selected2× attachments, while the Linux
software driver tested here rounds them to4×. Neither finding predicts a
Windows driver's behavior.

Optional controller configuration uses SDL game-controller semantics and keeps
menu navigation, flight actions, focus loss and disconnection explicit. Virtual
SDL devices verify the mapping logic; a physical pad still needs its own test.
The loadout preview now uses monotonic elapsed time with fractional carry and a
long-gap reset. Preserve that contract without changing the simulation clock.

The resource override pack remains bounded, same-size and nonrelocating. Apply
it only to the completed original allocation with matching source identity and
CRC, before relocation. The native C060 shadow path owns its own mesh storage;
old Windows scratch-buffer growth and shared-heap compensation are not a
portable requirement for direct native drawing. Validate actual native resource
lifetime and draw order instead of porting DLL-era memory-size patches.

## Dense-city submission and clipping findings (2026-11-02)

The native renderer now combines adjacent gameplay packets only when primitive,
texture handle, material, fog and visibility match exactly. A future backend
must preserve triangle order and flush before texture mutation/release,
readback, shadow suppression transitions and frame boundaries. Transparent
primitives are not sorted. Packet counts and hardware draw counts are separate.
The bounded queue and texture-handle index are portable C; their regression
fixtures should be run on the future Windows driver as well.

The OEM indexed and linked texture routines clamp projected XY without adjusting
UV/reciprocal depth. Native GPU output now keeps projected XY and relies on
homogeneous clipping. Preserve this contract in another backend; changing FOV
is not the correction. Checked grouped reads and compact geometry copies still
use the original resource ownership and bounds checks.

The optional `GP_ENGINE_PERF=1` probe uses Linux `clock_gettime(CLOCK_MONOTONIC)`;
a Windows build needs an equivalent monotonic timer. The function sampler uses
read-only `/proc/<pid>/mem` and ELF symbols and is Linux-only tooling. These are
porting notes, not Windows implementation or test evidence.

## 2026-11-02 combat sprites and submission stream

Keep 32-bit shift/OR colour packing at OEM49E9F0/49E480 and full-word alpha
comparisons at49C2D4; byte range assertions reject valid original calls. Preserve
unsigned shift semantics on any target compiler. Direct native additive ONE/ONE
must honour explicit source TEX key metadata: texture alpha zero alone cannot
mask its RGB under this blend mode. Discard keyed texels before fog/depth and
retain non-keyed blue. This is not evidence of OEM palette-zeroing.

The ordered geometry stream uses the existing OpenGL3.3 API and bounded CPU
storage. Preserve mutation/readback/end/teardown flushes and error latching if
porting it; do not reorder commands by texture. Windows driver performance,
context/error behaviour and image parity require separate tests. The Linux
Intel measurements do not establish Windows gains.

## Active native baseline and projected UV policy — 2026-11-02

The native Linux repository is now the sole development base. The retired
Wine/DLL mod is retained as read-only evidence, not a future implementation
branch. The local runtime asset view resolves to 39 verified port-owned files;
a future portable layout should retain manifest checks and relative asset
paths, without importing the former prefix layout or private test compositor.

Keep native GPU polygon decoding separate from exact OEM differential APIs.
Offscreen XY must reach homogeneous clipping with its attributes. The explicit
projected draw adapter chooses perspective-correct UVs even when logical OEM
state 4=0; ordinary UI/sprite draws keep the original state. All three varying-
RHW textured families use that boundary. Run the live-owner edge fixtures on
any future driver/backend, not just a directly constructed GPU material test.
Do not assume a vertex at width-1 was clamped incorrectly: the bounded original
projection trace matched the actual side boundary. Preserve original camera,
frustum and near-plane behavior unless separate evidence requires a change.

The current user profile enables C060 shadows, exact 2× MSAA and 4× AF with
nearest sampling. Driver sample-count support, AF limits and shadow appearance
need Windows-specific checks. No Windows build or runtime test was performed.

### Native shadow appearance follow-up — 2026-11-02

The Linux player-shadow path now suppresses deferred original shape draws at
resolved consumption, checks source payload/model/transform identity, and uses
250/255 core opacity with interpolated feather alpha. See
`SHADOW-APPEARANCE-20261102.md`. The guarded generated-C integration and CPU
geometry are portable source changes; the OpenGL checks and live validation
were Linux-only. A future Windows build needs its own rendering/lifecycle and
sample-count validation. No DLL patch or fixed-address heap expansion is added.

### Native depth and rendered receivers — 2026-11-02

`SHADOW-DEPTH-20261102.md` records common world/16 GPU depth converted with
the saved model transform scale, explicit world/cockpit depth layers, bounded
visible receiver collection, subpixel shadow joins and half-sigma feathering.
The OpenGL backend adds a shadow-only polygon offset to explicit material and
batch state. A future Windows backend must preserve all these depth/layer/decal
semantics and validate precision/MSAA independently; CPU fixtures alone do not
establish Windows rendering. Original reference decoder output remains separate.


## 2026-11-02 hard player shadows and debug F10

Continuous source-mesh union, hard clipping and steep receiver eligibility are
portable C. No extra graphics API or geometry-library dependency was added. F10
uses the existing DirectInput-compatible scan0x44 and input-generation/focus
contract; no native-host shortcut or saved-setting write was added. Projection
stays vertical. The native Linux checks do not establish Windows rendering,
focus behavior, MSAA or building-edge acceptance. See SHADOW-HARD-20261102.md.

## 2026-11-02 native debug key reassignment

Current native Linux debug controls are F2 free camera, F3 HUD and F4 player and other-vehicle shadows. The original DirectInput scan values are 0x3c, 0x3d and 0x3e, respectively. Windows portability of this native port remains unverified. Earlier F8/F9/F10 sections document historical builds.

## Optional smoke layer — 2026-11-02

The [native smoke experiment](SMOKE-PASS-20261102.md) uses GL 3.3 framebuffer,
multisample texture and stencil operations resolved through SDL. It adds no Linux
API to rendering. All GPU evidence is from Linux/Intel; other drivers and Windows
remain untested. The feature is disabled by default because the measured complete
GPU frames regressed. Do not enable it in a Windows port based on the pixel
fixtures alone.

## 2026-11-02 restored developer screens

The [weapons editor and level chooser](DEBUG-TOOLS.md) use portable C state,
existing SDL input snapshots and the native renderer. Their generated-source
hooks assume the supported OEM executable and must retain occurrence-count
checks on another host. Keyboard event consumption uses the existing SDL mutex;
the feature adds no Linux-only runtime API. Linux private-display observations
use `/proc` in the separate test harness and do not establish Windows behaviour.

## Campaign selection and demo files — 2026-11-03

Campaign selection reuses original completion/save/load code; hiding the native
chooser does not affect persistence. Ordinary recording now follows those same
campaign rules. Playback alone owns temporary campaign/options/ammunition isolation
through mission cleanup and restores it on frontend return.

Version-2 demo file handling uses POSIX directory scans, exclusive creation,
immediately unlinked open temporary journals, 64-bit seek/tell offsets, truncation,
flush/synchronization and hard-link publication without replacement. A Windows
implementation must supply equivalent checked operations and preserve these
ownership rules:

- Each ordinary mission owns one private journal handle. Closing the mission or
  process releases its temporary storage; use a checked delete-on-close equivalent
  rather than assuming POSIX unlink-while-open behavior.
- R opens a unique partial recording, copies required preceding mission history
  and appends complete records. Stop, restart, mission switch and normal teardown
  update and synchronize its header before publishing without overwriting an
  existing recording. Storage failure retains recoverable partial data where
  possible, and incomplete files stay out of the browser.
- Playback streams from a separate reader. A rewind restart retains that reader;
  a real mission exit releases it. File offsets and timeline/count fields must
  stay 64-bit, including on Windows where `long` is 32-bit. Use checked 64-bit
  offset APIs and verify truncation, file-size validation and large-file errors.

The version-2 format has a 256-byte header, layout revision 5 at header offset 28
and 288-byte records. Integer fields are explicitly little-endian; the semantic
and eye-camera byte blocks retain the original x86 representation and must not
be replaced by host-native structs. The recorded view and both camera blocks
are installed only for simulation, then the spectator state and associated OEM
camera configuration are restored. Preserve both view fields: offset 188 before
the action callback, and offset 184 after it/before simulation. Playback installs
each at its corresponding boundary so a callback's own view transition cannot
override the recorded simulation view. Configuration blocks at offsets 192 and
228 each carry nine complete 32-bit words for those same boundaries. Install
each block with its view, then restore all nine spectator words afterward.
Preserve the full fixed-point words at `0x531224` and `0x531228`; do not narrow them
to their upper halves. Original opening-camera distance evolves inside simulation,
so keeping only spectator-side configuration discards state required for playback.
Type-2 records carry visibility-query sequences in chunks of up to 248 one-byte
`(site << 1) | visible` tokens. Preserve the 54 original read-site IDs: the prior
51 remain unchanged and animation/expiry reads `0x401f5a`, `0x40209a`, `0x402db6`
are appended. Preserve their
ordering, the 65,536-query per-step bound, complete chunk ordering, and exact
read-site sequence/count validation. Only the read result's low bit is replaced;
other bits are preserved and object flags are never overwritten. Query capture
and substitution must remain scoped to action/simulation, recorded scan or animation
callbacks, leaving renderer reads untouched. Node addresses must not enter the
portable file format. Keep the failure latch after an executed query mismatch:
K/T must not retry a consumed action, and seeking must rebuild mission state
before recovery. Earlier private
v2 development layouts are rejected; published version-1 native files remain
readable. Type-3 records run original animation tick `0x402038` in recorded order;
the live outer-frame call must stay suppressed during v2 playback and paused
timelines must freeze recorded ticks. Traffic AI consumes the resulting vehicle
orientation, and expiry callbacks make ordering significant. Preserve this across
different Windows render cadence and seek budgets. Each action/event/query record
is 288 bytes; combined input, animation and query rates plus preceding history
determine file growth, whose current measured rate remains pending.
No fixed recording time or step cap should
be added as a substitute for correct large-file handling. The shipped attract
demos retain their original cutoff and separate bounded resource ownership.

The playback bar uses existing native render packets and the single input
snapshot. Its Alt pointer changes temporary input ownership, without extra mouse
polling or capture-mode changes. Spectator camera/free look and time-stop use
the host clock while playback supplies recorded simulation time. Validate held
keys, focus loss, pause/seek and cleanup with the Windows input/window path; Linux
private-display acceptance does not establish Windows behavior. Keep the guarded
source integrations and original executable identity checks on the new host.

See [DEMO-TOOLS.md](DEMO-TOOLS.md) for current format and lifecycle ownership,
including the required controller/joystick capture review when device support
improves and the future visible Demo Playback menu entry. Portable format and
native C UI code alone do not establish Windows runtime acceptance.


## Loading artwork — 2026-11-03

Loading-artwork selection and crop placement use portable C and the shared
GPMENU01 pack. OEM loading scope is integrated in generated source, not a Linux
binary patch. A Windows adapter must preserve the same frontend lifecycle,
source-alpha upload and actual-pixel viewport mapping. The new Linux evidence
does not establish Windows visual or loading acceptance.

## 44,100 Hz sound setting — 2026-11-03

**Superseded on 2026-11-04:** the 44,100 Hz effects extension and its test
were removed. This section records the previous build; see [current audio
settings](AUDIO-SETTINGS.md).

The native Linux integration extends the original option token table and
normalizes voice steps for a 44,100 Hz effects mix. It leaves source media and
SDL music rates intact. See [audio settings](AUDIO-SETTINGS.md). No Windows
build or device validation was performed for this change.

## Audio rollback and briefing rotation — 2026-11-04

The lift no longer includes the removed 44,100 Hz effects extension.
`integrate_loadout_spin.py` now guards both the loadout angle at `0x00427890`
and the briefing angle at `0x00427AAE`; both use elapsed time with independent
clock state. The 113-test result, focused sanitizers, original-audio waveform
comparison and private Mission 1 scope are documented in
[audio settings](AUDIO-SETTINGS.md), [preview rotation](LOADOUT-SPIN.md) and
[dated evidence (reference)](HISTORICAL-REFERENCES.md#ref-8ed2a876dc77). The monotonic clock
wrapper is validated on Linux; future Windows integration remains untested.


## Selective bloom — 2026-11-05

Selective bloom uses the existing OpenGL loader, packed floating RGB attachments and exact multisample matching. Linux Iris Xe checks do not establish Windows context, attachment support or performance. Optional target failure disables bloom; port validation remains open. See [implementation and evidence](SELECTIVE-BLOOM.md).
