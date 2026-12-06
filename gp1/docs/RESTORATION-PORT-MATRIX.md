# Restoration port matrix — Stage 3 starting inventory

**Historical starting inventory, not a current missing-feature list.** The
`present`, `partial` and `missing` headings below describe the pre-Stage 3
audit. Native implementations now cover many of those former gaps, including
the optional C060 player shadow. Use [NATIVE-BASELINE.md](NATIVE-BASELINE.md)
for the current source-backed comparison. Preserve the original C058 mod and
isolated C059/C060 experiments as read-only references; native is the sole
active development baseline.

This is the native port contract established on 2026-11-01, before Stage 3
implementation. It records existing features, then-current user choices and source
entry points. **A listed plan or implementation seam is not a native pass.**
Native Stage 1/2 proves Mission 1 and a copied-save load into Mission 2 briefing;
it does not prove the entire campaign. This audit launched no game.

The original PC OEM v1.19.2 release remains the behavioral reference. The old
restoration's normal installation is **C058/bundle035**. C059 and C060 shadows
are separate approved experiments, not silently installed features. All old
files, assets and prefixes are read-only during this inventory. Machine-readable
settings, source hashes and feature records are in
[evidence/restoration-port-inventory.json (reference)](HISTORICAL-REFERENCES.md#ref-9dff31d6105d).

Old references below are relative to the preserved `g-police` repository in the
sibling `historical restoration` project. Native references are
relative to this `native-recomp` root. C060 source is in this project's sibling
`outputs/aircraft-shadows-c060/src/`. Original addresses identify generated
functions/call sites, **not permission to patch executable code**. Any source
integration must be exact-release checked, reproducible after a fresh lift, and
cover all generated aliases. Handwritten modules should receive explicit state
and native draw/input interfaces rather than retaining PE DLL detour code.

## Historical Stage 3 implementation update, 2026-11-02

The detailed feature sections below retain the starting inventory and required
proof; their `missing` and `partial` labels describe the pre-Stage 3 state,
not current missing features. Current implementation and acceptance are recorded
in STAGE3-ACCEPTANCE.md, DEVELOPMENT.md N027/N028 and the linked subsystem reports.
Native INI/import, input/camera/FOV/world options and Mouse editor are implemented.
The direct OpenGL renderer now covers45/45 guarded primitive entries and has
actual3200×2000, RGB8, exact2× MSAA flight evidence on the current Intel GPU.
Native menu masters, HUD/map text, FPS, sampler choices, gameplay-only SMAA and
exact menu-command reuse are implemented. Final182e31e1 passed85/85
optimized host checks and14 hidden Intel GPU checks at exact2× MSAA. Repeated high-resolution
X11/Wayland mission/menu lifecycle and normal Wayland UI Quit passed. The optional
resource override loader and controller bindings are native and remain disabled
by default. C060 receiver shadow validation at3200×2000/2× MSAA darkened4,595
pixels with none brightened; shadows remain off by default. The final source-clean
build and ordinary-launcher lifecycle passed; the native backend is now active
in the existing shortcut. See STAGE3-ACCEPTANCE.md. Full campaign progression
is reserved for the user's testing; physical controller/extra-button behavior
requires the relevant hardware. Windows implementation/testing and installers
remain deferred.

## Historical old-mod choices at the 2026-11-01 inventory

These were the authoritative **starting** settings of the former mod, not the
current native INI or a recommendation to reactivate that installation. The
recorded inputs were `GPoliceMod.ini` and
`GPolice.cfg` beside the active OEM executable, located through
`ACTIVE-BASELINE.json`. The INI SHA-256 is
`cb18d7b464f06949904d3db8511dbd9c0cdc4831d265d0253d7f71e1ddd0bbd5`; CFG SHA-256 is `b5b4a948219e6dc4891cc4932f733080b3a89be4f31ff8ff886765fbeb3ce62c`.
They still match the native controls import's recorded source hashes.

| Setting | Current choice |
|---|---|
| Display | 3200×2000 fullscreen, 16:10, nearest presentation |
| Camera | Hor+ at 100%; atmosphere mode **scale 1**; civilian extension on |
| Geometry | Full original detail; corrected current-dome panels and ordering |
| Colour / pacing | 32-bit; **VSync off** |
| Anti-aliasing | **MSAA 2×**, menu AA off; prior available options off/MSAA2/4/SMAA |
| Filtering | **Crisp anisotropic 2×**, mipmaps on; legacy Filtering off |
| Gameplay text/map | Vector lettering, stroke150%; scaled map; HUD visible |
| Free camera / FOV | F8 camera on, speed30000, sensitivity100; F9 HUD; numpad FOV on |
| Menus/movies | Four supplied replacements on; centred4:3 frontend and movies |
| Input | Imported modern keyboard + relative mouse100/100, normalY, Q/E strafe; left Fire/right Scan; wheel next/previous180ms |
| Diagnostics | FPS and memory logging on; native crash logs already implemented |
| Desktop | Keep desktop mode/scale unchanged; X11 and Wayland supported targets |
| Original hardware profile1 | Lensflare/Haze on, Traffic HIGH, V_FAR, animated textures V_HIGH, Gamma NORMAL |
| Audio | Effects5, music5, stereo22.05kHz, reverb off, in-game music on |

Historical statements that current AA is SMAA, AF is off/4×, atmosphere is2/100,
or VSync is on are superseded by these actual saved values. Do not overwrite
later edits. The native importer intentionally imported controls only; Stage 3
must migrate other choices explicitly without replacing newer native settings.
Hardware profile2 has different traffic/depth/animation settings and must remain
a distinct profile rather than accidentally overriding profile1.

## What was native before Stage 3

Local original-data access, movie decoding/custom audio, music playback, modern
flight keys, relative steering, button/wheel actions, scripted Fire, Q/E movement
and its independent lean have native C implementations. The original executable
is not run through Wine. Native controls source is `src/controls*.c`,
`src/dinput.c`; import policy is `scripts/import_mod_controls.py` and
`config/mod-controls.json`. Crash reporting is `src/crash.c` and the launcher.

The accepted software gameplay reference is 640×480, normally presented in a
1280×960 SDL window. That does **not** supply the user's3200×2000 renderer,
restoration artwork, atmospheric range or AA/filtering enhancements. F8/F9 and
numpad FOV are explicitly absent from the Stage1/2 controls port. The working
original Mouse settings screen restoration has also not been ported.

## Historical feature inventory and native implementation seams

`present` means source exists and bounded Stage1/2 checks are recorded; it does
not certify every mission/device. `partial` needs the stated completion work.
`missing-approved-experiment` is authorized restoration work with explicit
experimental acceptance limits. Priority0 preserves accepted functionality;
priority1 is engine/render/config foundation; priority2 ports dependent features;
priority3 is a disabled extensibility feature.

### Disc-free local data and original recordings — present

**Choice:** Original disc is installation input only; original local assets, original MPG decoder/custom audio and local CD PCM.

**Provenance:** C010-C011; `mod/src/local-music/gpmod.c`; `docs/MOVIE-DECODER.md`.

**Direct native seam:** src/compat.c; src/music.c; src/movie_kernel.c; scripts/asset_view.py; scripts/prepare.py.

**Required proof:** Stage2 Mission1 and save reload passed; verify later disc content and all music/movie transitions.

### Modern flight keys and durable rebinding — present

**Choice:** W/S thrust; A/D turn; arrows pitch; F fire; Space/L-Ctrl hover; Shift brake; C view; V next; Scan/Previous keyboard unbound. Apply once, retain later edits.

**Provenance:** C018-C019,C052,C055; `docs/CONTROLS.md`; `mod/src/strafe/codec.c`; `mod/shared/keyboard-profiles.json`.

**Direct native seam:** src/controls.c; scripts/import_mod_controls.py; config/mod-controls.json; integrate_controls.py:0x41F648/0x41F640.

**Required proof:** Imported original current CFG hash matches; original in-game edits survive. Expand across aircraft/campaign.

### Relative mouse look and input lifetime — present

**Choice:** Enabled100/100, InvertY=false, capture in flight; fractional0.15deg/count; pitch+/-16000; keyboard axis priority and held-input suppression.

**Provenance:** C026,C028,C053; `mod/src/input/mouse.c`; `mod/src/input/mouse-relative.h`; `docs/INPUT-ABI-C053.md`.

**Direct native seam:** src/dinput.c SDL_SetRelativeMouseMode; src/controls.c; integrate_controls.py:0x468D42/0x468EFB/0x42CA4D.

**Required proof:** Native X11/Wayland private movement and pause verified; visible X11 Mission1 accepted. Test desktop focus and other craft.

### Buttons1-8, wheel and scripted-scene Fire — present

**Choice:** Left fire/right scan; wheel up/down next/previous; absent WheelStepMilliseconds means180ms; duplicate suppression. Mapped Fire skips supported scenes.

**Provenance:** C052-C054; `mod/src/input/mouse-wheel.h`; `mod/src/mouse-menu/menu.c`; `docs/CUTSCENE-WHEEL-C054.md`.

**Direct native seam:** src/dinput.c event mapping; src/controls.c; src/controls_wheel.h.

**Required proof:** Existing component/private tests; physical buttons6-8 remain unverified; no wheel queue after pause.

### Q/E lateral thrust and separate lean — historical import

The PAL gunship slide supersedes the C055 tuning below for ordinary flight. Q/E and the configured controller and mouse strafe actions now share the same motion. See the [current implementation](WOJ-STRAFE.md) and [original-disc evidence](WOJ-STRAFE-20261107.md).

**Choice:** Q/E; speed2500; acceleration350ms/release300ms/braking90ms; visual lean10deg with180/280ms onset/release; preserve native yaw/collision.

**Provenance:** C055; `mod/src/strafe/`; `docs/STRAFING-C055.md`.

**Direct native seam:** src/controls_strafe.c; src/controls_strafe_math.h; src/controls_strafe_visual.c; setters0x4430B2/0x444C8D/0x445CE7 ->0x479F68.

**Required proof:** 3744 original speed comparisons and private contact/movement cases; alternate craft intentionally retains native path.

### Native Mouse setup UI and immediate persistence — missing

**Choice:** Restore native Mouse chooser; 50-150% slider, reverse, buttons1-3, OK/Cancel/Defaults; preserve custom X/Y and keyboard. Extended bindings remain configurable.

**Provenance:** C032,C052,C055; `mod/src/mouse-menu/menu.c`; `docs/MOUSE-MENU-C032.md`.

**Direct native seam:** Chooser0x4321E0; setup0x432D80; selector skips0x4324CD/0x432762/0x432821/0x432C73; commit0x433744; save0x432F1B; defaults0x4335D1; extend src/controls.c config API.

**Required proof:** Fresh-process persistence, cancel/no mutation, defaults, remap action then actual flight; do not save controller=MOUSE.

### Default direct startup with opt-in setup — partial

**Choice:** SkipSelector=true; original Hi-Res Movies; explicit setup still accessible. Hardware selection must become native backend selection.

**Provenance:** C029; `mod/src/startup/startup.c`; `docs/STARTUP-MOVIES-OVERLAY.md`.

**Direct native seam:** src/main.c startup_dialog; scripts/play_native.py --skip-startup; original dialog101.

**Required proof:** Current auto Play drives actual control102 but retains software default; new backend/default must show real requested resolution.

### Full-resolution gameplay, fullscreen and stable desktop — partial

**Choice:** 3200x2000 fullscreen16:10; nearest presentation; X11/Wayland; never change desktop mode/scale (ChangeDisplayMode=false).

**Provenance:** C020-C021,C028; `mod/src/display/display.c`; `docs/WIDESCREEN.md`; `scripts/launch-configured.py`.

**Direct native seam:** third_party/pcrecomp/runtime/win32hle/screen.c hle_screen_open/fullscreen; original mode0x4B08FC; render dimensions0x531938/0x53193C.

**Required proof:** Current accepted640x480 game in1280x960 window is not requested high-res; validate actual render dimensions, clicks, resize/fullscreen and OBS continuity.

### Hor+ camera and configurable FOV — missing

**Choice:** HorPlus=true; FOVScalePercent100; preserve original4:3 vertical FOV at16:10. Authentic4:3 selectable.

**Provenance:** C021; `mod/src/display/display.c gp_adjust_focal`; `docs/WIDESCREEN.md`.

**Direct native seam:** Camera call0x469F62 ->0x492610; original focal/projection setup; renderer viewport.

**Required proof:** Aspect/FOV matched camera tests; no post-render stretch or focal-only culling change.

### Numeric-keypad developer FOV — missing

**Choice:** Enabled; numpad1-9=10..90deg; minus100/plus110/decimal120; reset mission; not a persistent main FOV change.

**Provenance:** C047; `mod/src/display/display.c gp_debug_fov_input`; `docs/AF-FOV-C047.md`.

**Direct native seam:** Native input edge path and projection0x458E10; focal0x541D28, camera pointer0x525724.

**Required proof:** Compare actual horizontal image/FOV at10/120; suppress menus/pause; regenerate frustum together.

### Independent F8 camera — missing

**Choice:** Enabled; speed30000 sensitivity100 InvertY=false; WASD, Space up/L-Ctrl down, mouse, Shift4x, brackets; no label; mission continues.

**Provenance:** C042-C044; `mod/src/freecam/freecam.c`; `mod/src/freecam/camera-math.h`; `docs/FREE-CAMERA-C042.md`.

**Direct native seam:** View call0x43F6F3; cockpit0x458A85; teardown0x458C2A; src/controls.c input and shared strafe/cockpit seam.

**Required proof:** No aircraft transform/fire writes; movement, pause/focus, held-key cockpit return and repeated teardown.

### Independent F9 HUD/crosshair toggle — missing

**Choice:** HUD.Visible=true initially; F9 session toggle independent of F8; preserve pause/menu/transition overlay.

**Provenance:** C042-C043; `mod/src/freecam/hud.c`; `docs/FREE-CAMERA-C042.md`.

**Direct native seam:** Four native0x44C7D8 call sites; input edge path; renderer overlay layer.

**Required proof:** HUD/crosshair/FPS gone when hidden, pause readable, mission unaffected; decide whether to retain original hidden cosmetic-update behavior explicitly.

### Scalable angular flight lettering — missing

**Choice:** VectorText=true, TextStrokePercent150; original spacing/colours/128alpha; original bitmap option remains.

**Provenance:** C033,C035; `mod/src/text/text.c`; `mod/src/text/coverage.h`; `mod/src/text/glyphs.h`; `docs/TEXT-HUD-C033.md`.

**Direct native seam:** Native text entry0x44C184; direct native UI line/triangle API.

**Required proof:** Coverage alpha/joins and representative labels at native output sizes; frontend and cockpit art are distinct.

### Pause View colour and centring correction — missing

**Choice:** Inactive green40->100; selected value uses horizontal532490 rather than vertical532488.

**Provenance:** C037; `mod/src/text/text.c cockpit_label_attach`; `docs/COCKPIT-LABEL-C037.md`.

**Direct native seam:** Three original operand seams listed in cockpit_label_attach, lifted through versioned integration.

**Required proof:** Original and enhanced text modes both align; no string-position special casing.

### Map lettering/icons and objective layout — missing

**Choice:** HUD.ScaleMap=true; destination-only scaling, at2000px letters14->42px and bounded2x icons; header clears FPS.

**Provenance:** C037; `mod/src/map/map.c`; `mod/src/map/icon-guards.h`; `docs/MAP-SCALING-C037.md`.

**Direct native seam:** Bitmap draw0x46C1C0; original map text/width/init and23 objective/7 icon loads in map.c.

**Required proof:** Multiple mission objectives, footer bounds, map world positions and both scales; preserve atlas/font selector.

### Native top-right FPS counter — missing

**Choice:** ShowFPS=true; half-second successful presentation average; hidden with HUD.

**Provenance:** C029; `mod/src/overlay/fps.c`; `docs/STARTUP-MOVIES-OVERLAY.md`.

**Direct native seam:** Native presentation completion callback and gameplay overlay submission; screen.c frame/present boundary.

**Required proof:** Count presents, not input/update requests; distinguish refresh vs submissions and reused frames.

### VSync choice and unlocked gameplay presentation — missing

**Choice:** Current saved VSync=false; selectable true; do not alter game clocks, mission/audio timing.

**Provenance:** C030-C031; `mod/src/overlay/fps.c`; `docs/FRAME-PACING-C030.md`.

**Direct native seam:** screen.c SDL_Renderer creation/presentation; original timer/timeGetTime host boundary.

**Required proof:** Same input at60/120/unlocked: physics, collision, timers and sound; measure frame times. Current screen selects PRESENTVSYNC.

### Native32-bit colour with authentic original option — missing

**Choice:** ColourDepth32; retain original textures/palette relationships and selectable original precision.

**Provenance:** C038; `mod/src/renderers/gpolice_colour.h`; `docs/COLOUR-DEPTH-C038.md`.

**Direct native seam:** New direct renderer targets; d3d.c/d3d_raster.c and original software reference; avoid fake565 lock descriptions.

**Required proof:** Actual RGB8 target and source decode tests, gradients, CPU-drawn UI/fades; no frame conversion/promotion workaround.

### Configurable native AA; no menu AA — missing

**Choice:** Current ModernAA=msaa,2samples; options off/MSAA2/4 and prior selectableSMAA; maximumMSAA4; AA off frontend, restore gameplay.

**Provenance:** C035,C058; `mod/src/frontend/menu-aa.c`; `mod/src/renderers/d7vk-2.4-gp5.patch`; `docs/GRAPHICS-OPTIONS-C035.md`; `docs/MENU-IDLE-C058.md`.

**Direct native seam:** Native renderer multisample targets/resolve; optional built-in SMAA; explicit frontend/gameplay phase0x428218/0x457E33.

**Required proof:** Log actual selected sample count, test menu->flight->pause/return; do not inject vkBasalt or load old wrapper.

### Crisp minification with exact near texels — missing

**Choice:** Current crisp-anisotropic AF2, mipmaps=true; original TextureFiltering=false; modes native/nearest/bilinear/aniso/crisp,AF2/4/8/16.

**Provenance:** C033,C035,C046-C047; `mod/src/filtering/filtering.c`; `mod/src/renderers/d7vk-2.4-gp3.patch`; `docs/RENDERING-C046.md`.

**Direct native seam:** Direct renderer material sampler/mip generation; original material gates retained; no global sampler forcing.

**Required proof:** Nearest-identical magnified crops, minified roads, transparency/font atlas edges; keep per-material nearest exceptions.

### Extended current-dome scene and widened projection — missing

**Choice:** Retain configurable percent100..400/unlimited finite1048576..8388608; active atmosphere supersedes old unlimited default.

**Provenance:** C040-C044,C046; `mod/src/distance/{distance.c,wide-frustum.c,wide-depth.c,wide-grid.c,wide-ground.c,wide-object.c,wide-ratio.c,wide-tiles.c}`; `docs/DRAW-DISTANCE-C044.md`.

**Direct native seam:** Tile enumeration0x47194F; grid0x476248; camera0x469F42; original generated geometry seams identified in matching .S files.

**Required proof:** Current dome only; arithmetic bounds and exact in-range reference; no shared mission/AI range change or arbitrary infinity.

### Linked darkness/culling and complete dome — missing

**Choice:** Active atmosphere scale1, civilian extensiontrue;0 original visible range;100 maximum; walls/roof share same darkness/cull.

**Provenance:** C048-C051; `mod/src/distance/atmosphere.h`; `mod/src/distance/dome.c`; `mod/src/distance/dome.S`; `docs/ATMOSPHERE-C048.md`; `docs/DOME-ATMOSPHERE-C051.md`.

**Direct native seam:** Four face-fraction bridges in wide-ratio.S; dome0x4AA474 with seams4AA5EC/4AA826/4AAB1D/4AB03D/4AA987.

**Required proof:** Scale0/1/100; complete wall/roof; inward faces and portal traversal; save/restore seven range globals; no always-visible dome.

### Extended civilian visibility without density change — missing

**Choice:** ExtendCivilianRange=true; far follows active atmosphere; cap search radius127/width255, retain population/attempt/audio limits.

**Provenance:** C041,C044,C048; `mod/src/distance/traffic.c`; `docs/DRAW-DISTANCE-C041.md`.

**Direct native seam:** Five CivCar table refs and three init range reads enumerated in traffic.c; direct bounded native array.

**Required proof:** Population and actor behavior unchanged; nearby density may thin over larger coverage; preserve chosen HIGH hardware profile.

### Full original ground/queued Shape geometry — missing

**Choice:** FullDetail=true; no invented car models or resource resolution; native option retained.

**Provenance:** C045; `mod/src/distance/full-detail.c`; `docs/FULL-DETAIL-C045.md`.

**Direct native seam:** Ground branch0x476B5A; queued Shape link0x48FB3F.

**Required proof:** Near-detail resource IDs at distance; retain asset memory-pressure fallback, material and culling behavior.

### Expanded-scene ordering and lower boundary repairs — missing

**Choice:** Preserve correct cross-cell order and inward dome visibility, inside border/dome/interior sequence; no blanket Z forcing.

**Provenance:** C046,C049-C051; `mod/src/distance/wide-tiles.c`; `mod/src/distance/wide-tiles.S`; `mod/src/distance/dome.c`; `docs/GROUND-OVERLAP-C049.md`.

**Direct native seam:** Original passes0x4718AC/0x471A34; outside flag in0x47194F; dome0x4AA474.

**Required proof:** Matched poses inside/outside/border/roof/portal; fix underlying draw ordering or classified depth semantics in new renderer.

### Four supplied full-resolution menu masters — missing

**Choice:** Frontend.Enabled=true; resource1422general/1434debrief/1454brief/6935title;1430/1464 remain original; original-art mode selectable.

**Provenance:** C056; `mod/assets/menus/c056/replacements/`; `mod/assets/menus/c056/layers/`; `mod/src/frontend/menu-art.c`; `docs/MENUS-C056.md`.

**Direct native seam:** Resource-ID lookup/native asset loader; background0x4A7152; frontend phase0x428218.

**Required proof:** Preserve9 PNG hashes; cache native textures directly from canonical masters; no640 intermediate/upscale; live debrief included.

### Native-resolution menu geometry and correct hit testing — missing

**Choice:** Centred exact4:3 fit at3200x2000 gives2664x1998 at268,1; native logical640x480 layout; no art distortion.

**Provenance:** C056; `mod/src/frontend/frontend-display.c`; `mod/src/frontend/glyph-sampling.c`; `docs/MENUS-C056.md`.

**Direct native seam:** Viewport0x494494; native renderer UI transform; glyph builders0x49C4F6/0x49E736/0x49ECBE/0x49CB73.

**Required proof:** Invert same viewport for pointer; font atlas clamps and alpha shadow; gameplay640 mode not confused with frontend.

### Cached menu draws and original highlight pulse — missing

**Choice:** Keep original pulse explicitly selected; cache immutable backgrounds and only reuse completely identical frames; refresh on focus.

**Provenance:** C057-C058; `mod/src/frontend/menu-frame.c`; `mod/src/frontend/menu-frame.h`; `docs/MENU-PERFORMANCE-C057.md`; `docs/MENU-IDLE-C058.md`.

**Direct native seam:** Native renderer retained textures/draw list/present dirty flag; compare full ordered commands incl prelude/colours/UVs.

**Required proof:** Pulse, typing and selection animate; no per-frame GPU readback/copy/upload; measure actual presents not request count.

### Original movies full-height centred4:3 — partial

**Choice:** ScaleToHeight=true; stock original MPEG1 plus custom audio, no generic transcode.

**Provenance:** C029,C033; `mod/src/movies/movies.c`; `docs/MOVIE-DECODER.md`; `docs/STARTUP-MOVIES-OVERLAY.md`.

**Direct native seam:** src/movie_kernel.c; screen.c direct finished-frame texture presentation; original decode source dimensions.

**Required proof:** Native decoder exists; new display fit with sound sync/start/skip/end. Retire systemDirectDraw/GDI compatibility flags.

### Bounded optional resource-ID overrides — missing-disabled

**Choice:** Resources.Enabled=false; no generic replacement font pack selected; preserve disabled capability without inventing art.

**Provenance:** C036; `mod/src/resources/resources.c`; `mod/src/resources/catalog.json`; `docs/RESOURCE-OVERRIDES-C036.md`.

**Direct native seam:** Native resource loader seam from resources.c; same-size/header/CRC guards and original fallback.

**Required proof:** Corrupt/duplicate/trailing pack rejection, no unsafe relocations; opt-in original resource remains fallback.

### Resource lifecycle and memory/crash diagnostics — partial

**Choice:** MemoryLog=true; ReleaseExecuteBuffers=true old ownership intent; bounded per-run logs; native already adds fatal crash logs.

**Provenance:** C031-C032; `mod/src/stability/buffers.c`; `scripts/runtime_diagnostics.py`; `docs/STABILITY-C032.md`.

**Direct native seam:** src/crash.c; scripts/play_native.py; HLE d3d resource teardown, main lifetime.

**Required proof:** Keep owned-native resource release; measure mission/menu cycles and growth. Do not load patch DLL or copy unknown Release calls.

### Approved player geometry shadow enhancement — missing-approved-experiment

**Choice:** Latest requested C060 softness/roof-ground contact/opacity210; optional enhanced mode. Normal C058 has no Shadows key. C059 accepted; C060 not deployed.

**Provenance:** C059-C060; `../outputs/aircraft-shadows-c060/src/shadows/`; `old docs/SHADOWS-C060.txt`; `old mod/experiments/c060-source.patch`.

**Direct native seam:** Original player Shapes6390/6509; native collision adapter from collision-native.c; direct native mesh/draw submission; arena-native.c provenance.

**Required proof:** Havoc/Venom, roof/ground/slopes, focus/mouse, repeat allocation/release and controlled performance; not NPC/sun/self-shadow system.

### Safe expanded scratch/heap for enhanced shadows — missing-approved-experiment

**Choice:** Old candidate scratch512KiB->4MiB and sharedheap+3.5MiB preserves asset allowance; native port should use owned bounded buffers.

**Provenance:** C060; `../outputs/aircraft-shadows-c060/src/shadows/arena-native.c`; `old docs/SHADOWS-C060.txt`.

**Direct native seam:** Native allocation owner and draw-capacity guard; preserve original asset budget and actual available capacity.

**Required proof:** No resource-starvation token1 crashes; graceful omission on capacity failure; lifecycle/reload and budget tests.

### Preserve original graphics/audio settings alongside new native profile — partial

**Choice:** Hardware1 current Lensflare ON/Haze ON/Traffic HIGH/ViewDepth V_FAR/AnimTextures V_HIGH/Gamma NORMAL; FX5/Music5/stereo22.05k/reverbOFF. Hardware2 is a separate lower-detail saved profile.

**Provenance:** C018-C060; `installed GPolice.cfg`; `docs/SETTINGS.md`.

**Direct native seam:** scripts/import_mod_controls.py currently imports only controls; future versioned native config migration.

**Required proof:** Do not silently overwrite native user edits or import hardware2 over selected profile; preserve originals and one-time migration record.

## Assets and boundaries

The supplied menu composites are canonical runtime inputs, preserved alongside
five separate editing layers in `mod/assets/menus/c056`. Their original mapping:

| ID | Original | Supplied master |
|---|---|---|
|1422|General/B1|`ChatGPT Image 31 Oct 2026, 13_48_57.png` —1447×1087|
|1434|Debrief/db|`g-police-mission-debriefing-1448x1086-v1.png`|
|1454|Brief/PCMB|`g-police-mission-briefing-1448x1086-v1.png`|
|6935|Title|`ChatGPT Image 31 Oct 2026, 14_12_14.png`|

The last three are1448×1086. IDs1430 disc insertion and1464 loadout have no
replacement. The old pack is `GPoliceMenus.bin` (hash recorded in the JSON).
Port original masters/pack decoding into native textures; retain original art
as a user option. The supplied debrief omits the old GP watermark and title
cutout has coloured edge remnants; record these inherited differences rather
than silently inventing replacements. Original bitmap font detail is separate
from high-resolution output. Three C037 HUD concepts are unselected proposals,
not authorization for an interface redesign.

C060 is the latest approved shadow direction: player Havoc/Venom geometry,
softness, roof/ground receivers and opacity210. C059 was accepted; C060 was
requested but never installed in normal C058. C060's final mouse check did not
deliver input, so it is not a pass. Player shadows may be carried into an
optional enhanced mode after native validation; authentic mode keeps original
shadows. Do not generalize to NPC casters, sun lighting or self-shadows. Its
old scratch/heap compensation is an ownership lesson, not a reason to reproduce
a fixed-address memory patch in the native renderer.

The old mod never implemented horizon dithering, general large-ground-square
shading repair, distant light/silhouette effects, hidden weapons/demo restoration,
independent roll, a broad audio fidelity overhaul or a new HUD design. Keep these
as separate investigated/planned items, not missing existing modifications or
silently enabled features. The optional resource override loader exists but is
disabled and has no selected font pack. The supplied40-page manual is preserved
at old `media/manuals/g-police_win_manual_en_1ds.pdf` for eventual packaging;
installer creation remains deferred.

## Port the behavior, retire the workaround

The new executable must not load GPMOD/DDraw/D7VK/DXVK/dgVoodoo, inject vkBasalt,
require Gamescope, run Wine, manipulate a virtual desktop, or depend on GDI movie
presentation. Implement colour targets, AA, filtering, cached UI textures,
relative input, viewport mapping and resource ownership directly in native code.
Original asset decoding and static source generation are still necessary data
and build operations; neither authorizes a runtime Windows API conversion chain.
Do not fake16-bit surface descriptions over a32-bit renderer, use cursor warps,
resize the host window repeatedly to fix menu mapping, or preserve DLL detours.

An authentic presentation mode uses original art, original colour/texture and
range behavior, original shadows and4:3 composition. Enhancements remain
configurable independently; modern controls need not be tied to enhanced art.
Use the accepted software/reference path and original instructions for comparison
while introducing a direct modern renderer. Keep simulation/collision/AI/mission
logic unchanged unless a demonstrated defect or explicitly requested enhancement
requires alteration. Geometry-order fixes should live in explicit scene/draw
logic; global depth forcing is not a faithful substitute for classifying original
transparent/overlay/ground semantics.

## Recommended implementation order

1. Preserve Stage1/2 executable, saves, source manifest and tests; establish a
   versioned native configuration that imports only missing choices once.
2. Implement direct native rendering/window/viewport ownership with original
   geometry/materials and safe release paths. Validate unchanged physics/timing,
   menu-to-mission transitions and actual3200×2000 rendering before AA polish.
3. Add Hor+, chosen colour/filter/MSAA2/VSync behavior, source-level range/dome/
   occlusion fixes and full detail, with original-mode comparisons.
4. Port Mouse settings, F8/F9/FOV, vector/map text and FPS through explicit APIs.
   Existing controls and strafe share camera/cockpit seams: compose their effects
   once, preserve native bank and gate held input on camera/focus transitions.
5. Load supplied menu masters directly; transform UI geometry and hit tests
   together, cache textures/draws, keep pulse, turn AA off for frontend.
6. Port optional C060 shadows using owned bounded native data and test Havoc and
   Venom plus reload/focus/performance. Keep currently unimplemented artistic
   proposals separate.
7. Expand campaign/subsystem evidence continuously. Full Stage3 acceptance needs
   representative later missions, aircraft/weapons/effects, scripted transitions,
   saves and eventually the complete campaign; it cannot follow from this audit.

Windows is documentation-only under the latest user instruction. Record portable
SDL/graphics/audio contracts, file case/path behavior, guest32-bit versus host
pointers, x87/compiler constraints, allocation ownership and dependency licenses.
Do not divert implementation or acceptance into Windows wrappers/installers.

## Remaining choice ambiguities

No routine choice needs to block development. The current installed INI resolves
ordinary graphics/input preferences. Treat C060 as an approved optional enhanced
feature while preserving original shadows and its explicit unverified limits.
If a later native implementation requires a new artistic design, a different
simulation model, NPC shadows or replacing an unselected HUD concept, obtain a
specific decision then; none is implied by porting existing modifications.

## Directory-level restoration contract (user clarification)

The user explicitly requires recreating the maintained INI and other directory
adjustments in the native version. This is broader than compiling feature code.
The native launcher and executable must find their own documented, editable
`GPoliceNative.ini` in the native game directory; expose the actual resolved path
and preserve comments/user edits where possible. The old installation's INI is
read-only import provenance, never the native live configuration. Native saves
and mutable state remain separate from original asset files. Import once, retain
later edits, and keep an immediate recoverable backup for migrations.

| Existing artifact/adjustment | Native disposition |
|---|---|
|`GPoliceMod.ini` beside old executable|Recreate as native-owned editable configuration; carry current choices and clearly document which settings are implemented. Do not present unimplemented options as functional.|
|`GPolice.cfg` / `GPolice.sav`|Keep original compatible serialization/private save overlay and native saved progress. Import controls/preferences once; never overwrite completed native Mission1 save with old mod save.|
|`GPolice.cfg.before-mod-controls`, `.before-mod-display`|Keep old backups untouched; native migrations create their own distinctly named backups/markers.|
|`GPoliceMenus.bin` and nine preserved PNG masters/layers|Native resource-ID loader or direct source-asset cache; no DLL dependency. Keep masters/layers unchanged and original-art option.|
|`GPoliceRenderer.conf`|Old generated wrapper configuration is not a native runtime dependency. Express supported renderer choices in the native INI; do not copy stale wrapper flags.|
|`GPMOD.dll`, `ddraw.dll`, `D7VK-LICENSE.txt`|Remain with old restoration for preservation. Native executable links its own source; do not load/copy these as a solution. Retain attribution/licenses if source algorithms are reused.|
|`gpolice.exe`, `lingo.dat`, original RDR/RDA/RDT/MPG/audio assets|Original release identity and data remain preserved. Native AOT executable/source manifest identifies its reference; no Windows executable launch. Native data path must be explicit and case-safe.|
|`GP-unins.isu`, `unins.exe`|Old installer artifacts, no native runtime role; do not reproduce Windows uninstaller or alter the old installation.|
|Applications-menu entry/icon|Existing `gpolice-recomp.desktop` / `gpolice-recomp.png` already name G-Police Recomp; continue pointing to the native launch path and current native configuration. Preserve separate old G-Police item.|
|Short `g-police` command|Currently points to old restoration. Do not silently repoint it. A separately named native command can expose native launch/setup/profile options.|
|Per-run logs, crash records, memory diagnostics|Keep native-owned retained run folders and executable/config hashes; add the requested memory diagnostics without host-global services.|
|Startup selector/default and explicit setup route|Carry the convenience into native display/configuration selection; no hard-coded Windows hardware selector workarounds.|
|Original manual and setup screenshot archive|Preserve existing manual/hash and evidence for Stage4; make manual discoverable when packaging is eventually requested.|
|Private test launch tools and rollback history|Keep scoped silent display/audio helpers and versioned evidence; these are development tools, not dependencies of ordinary play.|

Observed existing native desktop entry selects `scripts/play_native.py --video
x11`, `build/gpolice-native`, and the native project working directory. Its icon
is the local hicolor32×32 `gpolice-recomp.png`. The normal old `g-police` command
and G-Police desktop entry still select old `scripts/launch.sh`. This inventory
changed none of them.

## Direct native rendering seam appendix

Source pointers below were cross-checked against current generated C and retained
`docs/RENDERER-ASSETS-C030.md`, `HORIZON-GRADIENT-C044.md`, and mod module source.
They identify a feasible boundary **before** legacy DirectDraw/D3D objects.
They are not a complete primitive/material schema or proof of a new backend.

| Boundary | Original function/data |
|---|---|
|Hardware callback registration|`0x493D28` (current generated `recomp_0092.c`)|
|Other renderer callback registrations|`0x4AC8C8` (`recomp_0113.c`) and `0x4B0C4C` (`recomp_0119.c`); use their tables as reference rather than assuming hardware callbacks are always selected.|
|Texture registration|`0x525600 -> 0x4A1CB4`;72-byte native entries at`0x5429E0`; existing handle reuse.|
|Texture preparation/upload boundary|`0x4A202C`, `0x4A28E8`, `0x4A3AC8`; original palette/bitmap resolution upstream of old surface creation.|
|World face dispatch|`0x48D660`; material flags at`0x53E048/49/50`, prepared record pointer`0x53E014`; routes several textured/untextured and clipped variants.|
|Representative prepared-face callbacks|`0x52565C -> 0x496C30`, `0x52568C -> 0x496FC4`; flat face entry`0x4968AC`, related`0x497368` and others must be classified, not skipped.|
|Line entry / hardware callback|`0x46C3E0`;`0x525630 -> 0x495274` or`0x495CA8` depending capability branch. Mod `text/watcom-text.S` documents registers EAX/EDX/EBX/ECX=x0/y0/x1/y1 and stack RGB/flags.|
|Sprite entries|`0x525638 -> 0x49C2D4`, `0x52563C -> 0x49C778`, `0x525640 -> 0x49D0B4`, `0x525644 -> 0x49E480`, `0x525648 -> 0x49E9F0`, `0x52564C -> 0x49DA44` (hardware table).|
|Horizon quad|`0x451430 -> 0x455AB4`; call`0x455D1D` dispatches`0x5256E0 -> 0x49F330`; four vertices, coloured top/black bottom, no texture.|
|Gameplay text / frontend text|`0x44C184 -> 0x46C1C0` versus frontend string`0x425F48 -> 0x42688D -> 0x46C184`; preserve distinct metrics.|
|Full menu background|CPU-copy call`0x4A7152`, callback`0x5256FC -> 0x4A7168` in hardware table; replace with explicit native image draw, not a fake legacy surface.|
|Phase|Frontend`0x428218`; gameplay selection call`0x457E33`; native resolution globals`0x531938/0x53193C`.|
|Legacy flush/end/present to retire|`0x4A0D08 -> Execute at0x4A0E07`;`0x494DC0` flush/EndScene;`0x4B02A4` presentation. These are too late for a direct engine-to-renderer boundary if they continue interpreting D3D packets.|

The old hardware writer emits32-byte transformed/lit vertices: float
`sx,sy,sz,rhw`; uint32`color,specular`; float`tu,tv`. Struct replicas are in
`mod/src/frontend/check-display-core.py` and `check-glyph-sampling.py`. They are
useful proof of layout; the native renderer should own a typed equivalent and
explicit draw/material state rather than expose D3D execute-buffer APIs.
Native renderer instruction cursor is`0x57968C`, current texture handle`0x579640`;
these are legacy writer state, not a desired future interface.

Recovered model/queue evidence in C060 source:
`shadows/shape.h`, `shape.c`, `surface-shape.h`, `surface-shape.c` define validated
runtime SHP layouts: header0x56; Q8 scale+0x08; vertex/edge/face counts+0x0A/0C/0E;
32-bit vertex/edge/face/plane pointers+0x1E/26/2A/2E; LOD handle+0x4E and switch
range+0x52. These are guest addresses, never host pointer-sized structs.
`shadows/shadows.c` uses queued record resource-slot pointer+2 and model pointer+10;
queue call`0x47A51C -> 0x48F6F8`, direct call`0x47A526 -> 0x48FF4C`.
`surface-native.c` scopes native shape drawing at`0x487988`; allocator`0x4C1F84`.
`alpha-native.c` establishes the per-face state boundary`0x494A18` and face pointer
`0x53E000`. Preserve order and lifecycle; a zero lock count does not prove an
empty queue. Reuse decoded original geometry/collision data, not the temporary
DLL-injected shape/execute machinery.
