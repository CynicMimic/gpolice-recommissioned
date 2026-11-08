# G-Police: Recommissioned documentation index

For a fresh checkout, start with the [contributor build guide](../BUILDING.md). The [Mint checkpoint](MINT-XFCE-20261107.md) records an earlier installation on the maintainer’s machine.

Start here for the active native Linux port. The retired Wine/DLL restoration
and synced source files remain read-only references. The ordinary launcher uses
the native OpenGL backend. Current feature descriptions and historical evidence
serve different purposes; a dated report's test count or old shortcut does not
override a current guide.

See the [source distribution inventory](SOURCE-DISTRIBUTION.md) for archived documentation, design research and historical evidence.

## Find the answer

| Question | Start with |
| --- | --- |
| Where do I change mouse, keyboard, debug or gamepad bindings and select a device? | [Control Setup](CONTROL-SETUP.md) |
| How do I use an Xbox or another modern pad and switch between modern and PS1 layouts? | [Controller profiles and setup](NATIVE-CONTROLLER.md), [Weapons of Justice PAL investigation](WEAPONS-OF-JUSTICE-CONTROLS-20261107.md) |
| How does the gunship strafe and bank? | [Flight implementation and rollback](WOJ-STRAFE.md), [PAL executable and mission measurements](WOJ-STRAFE-20261107.md) |
| What do the five graphics presets cost on the GTX 1660 SUPER at 4K? | [Current before/after and haze measurements](TRAFFIC-SHADOW-4K-20261108.md), [7 November reference](GRAPHICS-PRESET-PERFORMANCE-20261107.md) |
| How do I use the expanded graphics menu, presets and schema-2 INI? | [Graphics Setup](GRAPHICS-MENU.md), [implementation evidence](GRAPHICS-MENU-20261107.md), [layout, pointer and colour fixes](GRAPHICS-MENU-REFINEMENT-20261107.md), [slider, FOV and black-panel follow-up](GRAPHICS-FIXES-20261107.md), [post-mission style refresh repair](GRAPHICS-REFRESH-20261107.md), [approved design](GRAPHICS-MENU-PLAN-20261107.md) |
| What is the port called, and why do some filenames still use native/recomp? | [Project naming and compatibility](PROJECT-NAME.md) |
| How are the remaining angle-dependent dome cutoffs and distance precision handled? | [Distance repair and performance](RADIAL-DISTANCE-REPAIR-20261107.md), [player-centred distance and haze](PLAYER-DISTANCE-20261107.md) |
| Why did returning from Extreme gameplay crash, and where did the raccoon go? | [Menu return, resource reuse and expanded crash evidence](MENU-RETURN-CRASH-20261107.md) |
| Why did a scaled image abort during gameplay? | [Signed source-coordinate repair](NATIVE-QUAD-FAMILY.md#signed-scaled-source-crash-repair--2026-11-06) |
| What do Animated Textures levels change, and does Very High work? | [Effective options, Extreme restoration and gamma/bloom repair](GRAPHICS-OPTIONS.md) |
| What does traffic density control, and can it exceed High safely? | [Density budgets, collision capacity and increase assessment](TRAFFIC-DENSITY-20261106.md) |
| Why is Mission 4 traffic heavier near the first gate and some roads? | [Traffic distribution, steering bias and spawn rules](TRAFFIC-DISTRIBUTION-20261106.md) |
| How were maps assembled, what editor code survives, and how could NPC behaviour be visualised? | [Map authoring, editor residue and AI visualisation study](MAP-AUTHORING-AND-AI-VISUALISATION-20261106.md) |
| How does traffic work, and what does SetMood actually do? | [Expanded traffic and SetMood report](TRAFFIC-AND-SETMOOD-REPORT-20261106.md) |
| How does NPC AI work, and which improvements are supported by probes? | [NPC AI investigation and ranked improvements](NPC-AI-STUDY-20261106.md) |
| How does selective bloom work, and how do the variants compare? | [Implementation, settings and comparisons](SELECTIVE-BLOOM.md), [Reverted 4K High/Extreme experiment and rollback verification](BLOOM-PERFORMANCE-20261108.md), [the November 6 G shortcut test](SELECTIVE-BLOOM.md#global-g-toggle--2026-11-06), [HUD/menu selection](SELECTIVE-BLOOM.md#hud-and-menu-selection--2026-11-06), the [softer spread](SELECTIVE-BLOOM.md#softer-wider-spread--2026-11-06), the [complete source audit](SELECTIVE-BLOOM.md#complete-source-and-draw-path-audit--2026-11-06) and earlier [runtime coverage correction](SELECTIVE-BLOOM.md#coverage-correction-from-user-comparisons--2026-11-06) |
| How are weapon, explosion, exhaust and smoke effects built, and what would faithful upgrades require? | [Effects source study and replacement assessment](EFFECTS-STUDY-20261105.md) |
| How do remastered HUD artwork, chunkier digits and adjustable phosphor intensity work? | [Installed phosphor HUD](HUD-PHOSPHOR.md), [source study and review](HUD-PHOSPHOR-REVIEW-20261104.md) |
| How does world haze avoid building-top steps, reduce banding and cut replay overhead without changing pixels? | [Current haze implementation and measured comparison](WORLD-HAZE-20261106.md) |
| Can haze be anchored to maps, and are its colours random? | [Implementation approach, colour evidence and difficulty](HAZE-MAP-APPROACH-20261106.md) |
| What works now, and what remains open? | [Native baseline](NATIVE-BASELINE.md) |
| How do the monitor, submenu/video zooms, CRT effects and menu FPS work? | [CRT presentation](CRT-PRESENTATION.md), [FPS display](NATIVE-FPS.md) |
| How are reconstructed fonts applied to native menus? | [Native menu font rendering and preserved source archives](FONT-RECONSTRUCTIONS.md) |
| What audio rates and source channels are available, and was briefing speed checked? | [Audio settings and source inventory](AUDIO-SETTINGS.md) |
| Why do briefing and weapon models rotate at a fixed speed? | [Menu preview rotation](LOADOUT-SPIN.md) |
| How is the engine organized? | [Architecture and ownership](ENGINE-ARCHITECTURE.md) |
| How are the marked widescreen cockpit gaps completed? | [Cockpit completion, brace seams and pause consistency](COCKPIT-COMPLETION.md) |
| How do shadows work, including INI modes, distance fading, offscreen vehicles and roofs? | [Current shadow implementation](SHADOWS.md) |
| How do I freeze action and move the camera? | [Assign the camera controls](CONTROL-SETUP.md), [camera behaviour](CAMERA-TOOLS.md#time-stop) |
| How do I record or play a demo? | [Play Demo and Record Demo](DEMO-TOOLS.md) |
| How do I edit ammunition or choose a campaign mission? | [Weapons editor and level selection](DEBUG-TOOLS.md) |
| Which settings and debug keys should I use? | [Native configuration](NATIVE-CONFIG.md), [camera controls](CAMERA-TOOLS.md) |
| How do I build, reproduce or test a change? | [Repository README](../README.md), [clean builds](BUILD-REPRODUCIBILITY.md), [testing](TESTING.md) |
| Why could shadows show through untextured facades? | [World-depth correction and regression coverage](NATIVE-POLYGON-VARIANTS.md#world-depth-and-shadow-occlusion--2026-11-05) |
| What evidence supports the current shadow renderer? | [INI coverage and distance](SHADOW-SETTINGS-20261103.md), [Offscreen orientation correction](SHADOW-ORIENTATION-20261103.md), [custom GPU widths](SHADOW-WIDTHS-20261103.md), [GPU edge feather](SHADOW-FEATHER-20261103.md), [GPU stencil implementation and measurements](SHADOW-GPU-20261102.md), [earlier receiver correction](SHADOW-RECEIVERS-20261102.md) |
| What happened to the separate smoke-buffer optimization? | [Smoke anti-aliasing optimization, measurements and default-off decision](SMOKE-PASS-20261102.md) |
| What documentation must accompany development? | [Project rules](../AGENTS.md), [documentation policy](DOCUMENTATION.md) |
| What did the documentation audit find? | [Audit report](DOCUMENTATION-AUDIT-20261102.md) |
| What happened earlier? | [Development ledger](DEVELOPMENT.md), [conversation archive](conversations/README.md) |

## Reading the catalogue

The first groups contain operating guides and feature explanations. Many also
retain dated validation sections: read the current status first, then use a
recorded result only for the build and scope it identifies. Renderer source
studies retain useful OEM contracts and exact comparisons, but older statements
about unwired hooks belong to their investigation stage. Native integration is
summarized in [NATIVE-RENDERER.md](NATIVE-RENDERER.md).

Dated change reports, milestone acceptance and archives preserve history. Do
not restore their old settings, use superseded debug keys, or resume deferred
work merely because an old report describes a next step. The documentation
policy requires these links and status notices to be maintained with changes.

## Current guidance and project rules

- [Documentation policy](DOCUMENTATION.md)
- [Current recording/playback transport](DEMO-TOOLS.md) and [transport evidence (reference)](HISTORICAL-REFERENCES.md#ref-29ef73898f53)
- [Historical first demo restoration](DEMO-TOOLS-V1-20261103.md)
- [Documentation audit — 2026-11-02](DOCUMENTATION-AUDIT-20261102.md)
- [Active native baseline and restoration comparison — 2026-11-02](NATIVE-BASELINE.md)
- [Engine architecture and ownership](ENGINE-ARCHITECTURE.md)
- [Native directory settings](NATIVE-CONFIG.md)
- [World-anchored dome atmosphere](WORLD-HAZE-20261106.md)
- [Haze and Lensflare capability restoration](HAZE-LENSFLARE.md)
- [Combat polygon correction and original edge ordering](NATIVE-TEXTURED-VARIANTS.md#combat-edge-stream-correction--2026-11-03)
- [Direct native renderer](NATIVE-RENDERER.md)
- [Native vehicle shadows](SHADOWS.md)
- [Native testing and manual handover](TESTING.md)
- [Source-clean build and handoff](BUILD-REPRODUCIBILITY.md)

## Controls, camera, configuration and world behaviour

- [Player and civilian ship collisions](SHIP-COLLISIONS.md)

- [Imported mod controls](MOD-CONTROLS.md)
- [Native weapons editor and level selection](DEBUG-TOOLS.md)
- [Native camera tools](CAMERA-TOOLS.md)
- [Native debug controls — 2026-11-02](HOTKEYS-20261102.md)
- [Native optional keyboard override](KEYBOARD-CONFIG.md)
- [Native Mouse control setup](MOUSE-MENU.md)
- [Original UI configuration persistence — 2026-11-01](CONFIG-PERSISTENCE.md)
- [Native SDL controller bridge](NATIVE-CONTROLLER.md)
- [Native Hor+ and baseline FOV](NATIVE-PROJECTION.md)
- [Native world distance and original mesh detail](NATIVE-WORLD-OPTIONS.md)
- [Native input adapter review](INPUT-ADAPTER.md)
- [Original input ownership across movies](INPUT-LIFETIME.md)

## Presentation, media, diagnostics and host behaviour

- [Historical Racc implementation, removed 2026-11-07](RACCOON-BILLBOARD.md)
- [Billboard artwork, animation and level selection — 2026-11-03](BILLBOARDS-20261103.md)

- [Native presentation, loadout and loading replacements](NATIVE-PRESENTATION.md)
- [CRT monitor, video transitions and glass reflections](CRT-PRESENTATION.md)
- [Native gameplay FPS display](NATIVE-FPS.md)
- [Native menu command reuse](NATIVE-FRONTEND-CACHE.md)
- [Native SMAA option](NATIVE-SMAA.md)
- [Native original sprite storage orientation](NATIVE-SPRITE-STORAGE.md)
- [Native presentation of original movies](NATIVE-MOVIES.md)
- [Original movie kernels in native C](MOVIE-KERNELS.md)
- [Movie cancellation before engine shutdown](MOVIE-CLOSE.md)
- [Native CD music adapter](MUSIC-ADAPTER.md)
- [Loadout weapon rotation](LOADOUT-SPIN.md)
- [Optional native resource overrides](NATIVE-RESOURCE-OVERRIDES.md)
- [Native crash reporting](CRASH-REPORTING.md)
- [Native startup dialog rendering](DIALOG-PAINTING.md)
- [Isolated native audio capture](PRIVATE-AUDIO.md)
- [Read-only native state observation](NATIVE-OBSERVATION.md)
- [Native Wayland capability check — 2026-11-01](NATIVE-WAYLAND.md)
- [Cooperative guest thread scheduling](THREAD-YIELD.md)
- [Original-file preservation for native saves](OVERLAY-MUTATIONS.md)

## Dated shadow and renderer changes

- [Individual debris shadows — 2026-11-03](SHADOW-DEBRIS-20261103.md)

- [INI-selectable GPU shadow widths — 2026-11-03](SHADOW-WIDTHS-20261103.md)

- [GPU stencil shadows and optimization — 2026-11-02](SHADOW-GPU-20261102.md)

- [Native C060 player shadow port](NATIVE-SHADOWS-C060.md)
- [Native player-shadow overlap and appearance correction](SHADOW-APPEARANCE-20261102.md)
- [Native shadow depth, surface receivers and tighter feather — 2026-11-02](SHADOW-DEPTH-20261102.md)
- [Hard downward shadows, continuous silhouette and F10 — 2026-11-02](SHADOW-HARD-20261102.md)
- [Vehicle shadows — 2026-11-02](VEHICLE-SHADOWS-20261102.md)
- [Exact-output shadow optimization — 2026-11-02](SHADOW-OPTIMIZATION-20261102.md)
- [Offscreen vehicle shadows — 2026-11-02](SHADOW-OFFSCREEN-20261102.md)
- [Shadow receiver and occlusion correction — 2026-11-02](SHADOW-RECEIVERS-20261102.md)
- [Video review and native city performance — 2026-11-02](VIDEO-AND-PERFORMANCE-20261102.md)
- [Combat effects and city performance — 2026-11-02](COMBAT-EFFECTS-PERFORMANCE-20261102.md)
- [Screen-edge geometry and texture correction — 2026-11-02](EDGE-RENDERING-20261102.md)

## Renderer source studies and component contracts

- [Native GPU material boundary](NATIVE-MATERIAL.md)
- [Original `494068` material-mode selection](NATIVE-MATERIAL-MODE.md)
- [Original `4A09D0` material initializer](NATIVE-MATERIAL-INITIAL.md)
- [OEM logical material state: source trace and integration plan](NATIVE-MATERIAL-STATE-TRACE.md)
- [Native logical material-state tracker and session owner](NATIVE-MATERIAL-TRACKER.md)
- [Original `494A18` scene material transition](NATIVE-MATERIAL-SCENE.md)
- [Mixed material-cache handoff oracle](NATIVE-MATERIAL-SEQUENCE.md)
- [Native material translation boundary](NATIVE-MATERIAL-RESOLVE.md)
- [Depth-write ownership at the `499138` diagnostic stop](NATIVE-DEPTH-OWNER.md)
- [Native texture registration owner](NATIVE-REGISTRATION-OWNER.md)
- [OEM texture registration record at `4A1CB4`](NATIVE-TEXTURE-REGISTRATION.md)
- [Registration-to-upload slot ownership](NATIVE-TEXTURE-SLOT.md)
- [What owns the inherited state at `499138`](NATIVE-TEXTURED-OWNERS.md)
- [OEM textured polygon material events](NATIVE-TEXTURED-MATERIAL.md)
- [OEM textured polygon variants: geometry and material boundary](NATIVE-TEXTURED-VARIANTS.md)
- [Native original nontextured polygon variants](NATIVE-POLYGON-VARIANTS.md)
- [Native original line families](NATIVE-LINES.md)
- [OEM sprite/quad callback investigation](NATIVE-QUAD-FAMILY.md)
- [Live native scaled-image callback adapter](NATIVE-SCALED-ENTRY.md)
- [Scaled-image material packet and cache projection](NATIVE-SCALED-MATERIAL.md)
- [Native tinted sprite submission](NATIVE-TINTED-SPRITE.md)
- [UI material command slice](NATIVE-UI-MATERIAL.md)
- [Native original rectangle primitive](NATIVE-RECTANGLE.md)
- [Native auxiliary UI primitives](NATIVE-AUX-PRIMITIVES.md)
- [`49FA10` auxiliary triangle: native inherited-material adapter](NATIVE-AUX-TEXTURED.md)
- [Remaining native primitive boundary audit](NATIVE-PRIMITIVE-TAIL.md)
- [Mutable renderer operands](RENDERER-OPERANDS.md)

## Acceptance, history and deferred work

- [Native recompilation stage status — 2026-11-02](STAGE-STATUS.md)
- [Stage 3 Linux engineering acceptance — signed off 2026-11-02](STAGE3-ACCEPTANCE.md)
- [Engineering plan after the playable prototype](STAGE3-PLAN.md)
- [Stage 4 preparation](STAGE4-PREPARATION.md)
- [Mission 1 acceptance evidence](MISSION1-ACCEPTANCE.md)
- [Original campaign compatibility matrix](CAMPAIGN-COMPATIBILITY.md)
- [Stage 3 completed engineering handoff — 2026-11-02](MODEL-SWITCH-HANDOFF.md)
- [Restoration port matrix — Stage 3 starting inventory](RESTORATION-PORT-MATRIX.md)
- [Original prototype controls](PROTOTYPE-CONTROLS.md)
- [Deferred Windows port: findings only](WINDOWS-PORT-NOTES.md)
- [Language decision: retain generated C, allow Rust at explicit interfaces](LANGUAGE.md)
- [Native G-Police development record](DEVELOPMENT.md)
- [G-Police Stage 3 — paused handoff, 2026-11-01](history/model-switch-renderer-checkpoint.md)
- [G-Police conversation archives](conversations/README.md)
- [G-Police development conversation — anonymised text transcript (private transcript)](conversations/README.md)
- [G-Police native port: anonymised conversation and decision record (private transcript)](conversations/README.md)
