# Stage 4 preparation

This is a future-work and validation register, not authorization to resume
Windows packaging or to change the former Wine/DLL installation. Native
`native-recomp/` is the sole active development baseline; retain the C058
installation and isolated C059/C060 prototypes as read-only references.
See [current feature status](NATIVE-BASELINE.md). [Native vehicle shadows](SHADOWS.md)
already include the player, allies, enemies, civilians and eligible offscreen
casters. Remaining receiving/culling limits and broader acceptance are future
work; the initial shadow port is complete.

Stage4 starts from the native Linux implementation and its source/evidence
manifest. It does not erase outstanding campaign or device acceptance. The user
owns campaign progression testing; record reports in CAMPAIGN-COMPATIBILITY.md
with the running build identity where available. Windows work remains deferred
until explicitly resumed.

## Campaign and Linux release validation

Use the existing application-menu path, live INI and separate save overlay.
For each mission record start, representative weapons/enemies, scripted travel,
primary/optional objectives, success/failure, save and next-mission reload. Keep
training, secret missions, recorded demos and special aircraft/cutscenes distinct.
A static resource census proves file bounds, not executed game logic.

Retain crash logs, exact executable/config identities and read-only observations.
Reproduce failures with a copied save and ordinary input before changing logic.
Use original instructions/data as the behavioral oracle; do not infer mission
state or mark objectives complete to advance a test. A paused exact encounter
can be handed over immediately. Persistent in-mission save states remain a
separate feature with continuation/resource ownership work.

The private Linux probes establish native SDL Wayland and X11 operation on the
current Intel GPU. Before broader distribution test visible desktop focus,
alt-tab, fullscreen/window resizing, relative mouse capture, display scaling,
multiple monitors, different refresh rates and GPU drivers. Physical gamepads
require real-device acceptance when enabled. Preserve the desktop mode and
system mixer. Off-screen audio tests use the existing isolated silent sink;
nonzero PCM alone does not prove subjective mixing or synchronization.

Review optional C060 shadows on both craft and varied receivers. Keep optional
features separately configurable. Original indexed textures must not be confused
with a palette-limited framebuffer; full-colour native output preserves source
art rather than inventing replacement detail.

## Windows portability

Start with WINDOWS-PORT-NOTES.md. SDL/OpenGL/input/audio interfaces are shared;
POSIX virtual memory, threads/events, file paths and diagnostic/launcher services
need explicit Windows implementations. Preserve32-bit guest arithmetic and
separate original handles, registration indices, native texture tokens and GL
objects. Generated calls use placeholder return markers, not original caller
addresses; carry source-call context explicitly.

Validate x87 extended precision/rounding under the chosen Windows compiler and
architecture, then replay the bounded original-instruction oracles. A successful
Linux build does not establish MSVC or ARM correctness. Repeat original file,
case-insensitive path, private save overlay, thread/event, input focus and crash
report tests on Windows. Query actual RGB/depth/sample support; do not silently
replace an exact requested sample count.

Native Windows should consume original data and the native renderer directly.
Historical Wine/D3D wrapper findings remain references for the separate old mod,
not dependencies or release claims for this native build.

## Original-data installation and disc images

Installers are deferred. A later installer must identify supported OEM v1.19.2
by hash, retain original media, extract/copy the user's assets and original CD
music, then prepare native startup state locally. Mixed-mode BIN/CUE contains
audio structure absent from a data-only ISO. Do not discard that distinction.
The original EXE is an offline lifting/preparation input, not a runtime process.

Use a shared versioned data/manifest contract and small platform adapters.
Refuse silent overwrites; preserve later INI/keyboard/audio/graphics edits and
campaign saves. Keep immutable content separate from writable saves/logs.
Resolve relative installed paths without embedding this development checkout.
Provide a verified rollback and uninstall scope. Reusing an existing accepted
installation must not alter another game or the historical Wine restoration.

## Source and distribution

Keep original-derived generated C, prepared startup images, original executable,
game archives, movies and audio out of an unlicensed public source package.
Review restoration artwork provenance and distribution permissions separately
from its local use. Retain MIT attribution for the pinned SMAA shader/lookup
files and the pinned framework license/patch history. Local Git has no remote;
publication requires a separate request.

Reproduce from a fresh generated/build directory using the frozen-source checker,
including the complete patched framework, SDK, Python dependencies and SMAA
inputs. The current check is same-host source-clean reproduction, not a hermetic
or fresh-machine installer result. Add clean-machine/offline installer checks,
data identification failures, upgrade preservation and rollback before release.

## Optional future rendering performance work

The user asked about Vulkan and system utilization during Stage3; this is not
a request to add another backend to the current milestone. The current OpenGL
path submits individual prepared geometry packets, including state changes and
vertex/index uploads. Profile CPU and GPU frame time before selecting an API
rewrite. Adjacent compatible packet batching, reusable streaming allocations
and reduced redundant state are candidates within the existing backend. Keep
transparent ordering, original geometry/material semantics and menu/movie paths
covered by comparison tests.

A Vulkan backend could reuse the reconstructed geometry/resource interface,
but needs explicit image/buffer lifetime, synchronization, shader/pipeline
management, presentation and AA, plus equivalent X11/Wayland regression tests.
It does not automatically parallelize the original simulation. Shared mutable
game state, order-dependent events, original collision scratch and recompiled
execution state require separate ownership work before adding worker threads.
More resident RAM is useful only for measured caching benefits, not as a target
in itself. No CPU/GPU utilization percentage or Vulkan speedup is currently
verified; mixed-action FPS observations are not bottleneck measurements.

For this scope, a planning estimate for an optional Vulkan backend is several
focused development days for a prototype and a few weeks for validated feature
parity; it is not a benchmark-derived estimate or delivery commitment. Do not
start it merely because the user asked about benefits. Khronos documents the
application's explicit threading/synchronization responsibility in
https://docs.vulkan.org/guide/latest/threading.html and profiling guidance in
https://docs.vulkan.org/guide/latest/profiling.html.
