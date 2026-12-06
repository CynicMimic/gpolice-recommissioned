# Graphics menu implementation plan

## Final implementation adjustments

The later user requests supersede the corresponding proposal details below:
V-Sync is Off / On; Racc is removed from the menu, active INI and game; Display
FPS is added as the last More control and is independent of presets. FPS appears
only during gameplay with a smaller fixed pixel size. HUD and menu presentation
switch without restarting. See [the current guide](GRAPHICS-MENU.md) and
[implementation evidence](GRAPHICS-MENU-20261107.md). The original proposal
below remains design history, including its now-removed Racc/triple-buffer ideas.


Implementation was authorised after the design decisions below. See
[the current menu guide](GRAPHICS-MENU.md) and [implementation evidence](GRAPHICS-MENU-20261107.md).
The initial restart proposal for HUD/menu/Racc was replaced by a completed-frame
resource refresh after the user asked whether restarting was necessary.
Triple buffering remains visibly unavailable because this SDL/OpenGL backend
does not implement a verified three-buffer presentation queue.


Prepared 7 November 2026 for the native Linux port. This is a design and implementation proposal based on `graphics.odt`, the supplied Graphics Setup screenshot, the current source, and the user's answers. It does not install a menu or change the running game's settings. The separate [proposed INI (reference)](HISTORICAL-REFERENCES.md#ref-09df8d8dc918) describes the intended configuration after the new parser and settings implementation exist; the current executable cannot consume that schema.

The replacement will provide all **20 controls including Preset**, in the document's order. It will use a wider, taller panel with a visible scrollbar, retain the existing blue artwork and lettering, and make the displayed choices, saved INI and effective rendering agree. Medium will be the fresh-install default and the selected starting configuration for this user's update.

## Confirmed decisions

- Original selects the highest original quality settings, except filtering remains Nearest and AA remains Off. It also selects Original HUD, Original menus and Racc Off.
- Low, Medium, High and Extreme restore HD HUD and Recommissioned menus. Resolution, FOV, V-Sync, gamma, bloom intensity and shadow opacity remain independent preferences when changing presets.
- Presets compound in the order Original, Low, Medium, High and Extreme. Custom is derived from individual choices and cannot be selected directly.
- The user's existing installation will move to Medium when the implementation is installed. It will not retain the current Nearest plus AF 4 combination as an extra menu option.
- FOV means a horizontal angle at a 4:3 reference aspect. Wider screens preserve that vertical coverage and reveal more at the sides. The slider is 70–100 degrees, initially 90.
- Extreme animated textures retain their original replacement artwork. Racc remains an independent On/Off preference; On does not guarantee a raccoon image where Extreme replaces the sumo family. Revisit the Racc implementation as a documented future task, without changing Extreme's original selection in this work.
- Bloom intensity and enhanced shadow opacity start at the current live INI values, both **70%**, checked on 7 November. These are different from some historical template/parser defaults.

The document's “AI Instructions” column is used as the supplied feature guide within the user's planning request. It does not expand this review into an immediate game deployment or override the user's subsequent answers.

## Proposed menu layout and behavior

Keep the centered 4:3 frontend canvas within the current Recommissioned CRT presentation. Expand the settings panel horizontally to approximately 86% of that canvas and vertically from about 15% to 95% of its height. These are review proportions, not hardcoded output pixels. The mockup uses the current clean menu background and preserved reconstructed fonts; its simplified bezel is illustrative, not a replacement for the game's CRT shader or room artwork.

Keep GRAPHICS SETUP centered above the panel. Keep Preset fixed at the top of the panel and CANCEL and OK fixed at its bottom. Only the body containing Display, Advanced and More scrolls. Use left-aligned labels and a consistently aligned value column. Give each section a gap followed by a centered, bold white heading, as specified. Maintain the subdued grey values, green actions and amber selection accent of the existing interface, with sufficient dark backing to read over the detailed background.

Use a narrow but visibly draggable scrollbar on the right. Its thumb indicates the visible fraction; the track supports page jumps. Support the mouse wheel, drag, keyboard Up/Down, Left/Right, Page Up/Page Down, Home/End and the existing controller navigation route. Selecting an offscreen row scrolls it fully into view. Changing a row must not jump the list back to the top. Cancel and OK remain reachable without scrolling. Disabled rows keep their stored values, visibly dim, reject interaction, and are skipped during directional navigation.

Sliders display a number, use whole-number steps, and support both dragging and Left/Right. The long “Unlocked Draw Distance (not recommended)” label can wrap its parenthetical onto a second line without narrowing the value hit target. Rendering, clipping and hit testing must use the same scroll offset and the same CRT coordinate transform. No click may reach an obscured original-menu control underneath the new screen.

The inline mockup begins at the proposed Medium settings. Its controls demonstrate presets, derived Custom, sliders, disabled states, scrolling and local OK/Cancel. Resolution entries are illustrative; they are not a queried list of this machine's supported modes. Changing Menus in the mockup changes the selected setting only; it does not simulate all three artwork/font/CRT pipelines. The game implementation will apply the selected style after accepting the screen, so changing style cannot move the button under a pending click.

## Complete control specification

| Section | Control and choices | Initial Medium value | Implementation and acceptance condition |
| --- | --- | --- | --- |
| Fixed top | Preset: Original / Low / Medium / High / Extreme / Custom | Medium | Five selectable, cumulative definitions. Custom is a derived label. See preset ownership below. |
| Display | Resolution: supported display modes | Desktop resolution | Query the selected display, remove duplicates and reject unsupported renderer sizes. Preserve fullscreen preference. Show actual width × height, not the old 640×480 logical canvas. Recover to desktop mode when the saved mode fails. |
| Display | FOV: 70–100 | 90° | Store an angle, not the existing focal scale percentage. Use the agreed 4:3 horizontal reference with Hor+ widescreen behavior. |
| Display | V-Sync: Off / Double-Buffered / Triple-Buffered | Off | Add an explicit mode. Prove the distinct synchronization/queue behavior on supported backends. Do not relabel the existing boolean as three modes. |
| Display | Anti-Aliasing: Off / SMAA / MSAA x2 / MSAA x4 | SMAA | Reuse exact existing AA choices; retest SMAA with current bloom, haze, shadows and effects. Never substitute a different MSAA sample count silently. |
| Display | Texture Filtering: Nearest / Bilinear (Original) / Bilinear (Sharp) / Trilinear / Anisotropic x2 / Anisotropic x4 | Trilinear | Define all six separately; crisp close-up sampling is an explicit criterion for the enhanced modes. |
| Display | Gamma Correction: original fifteen levels, -4 through Normal to +10 | Normal | Keep the original transfer tables, names and step ordering. Preserve selective bloom recognition at every level. |
| Advanced | View Depth: original Near / Mid / Far / V. Far plus Further | Further | Original choices use their original range. Further uses the checked atmosphere-scale-1 range. Disabled while unlocked distance is On. |
| Advanced | Bloom: On / Off | On | Use the existing global selective world/HUD/menu bloom owner. Do not conflate it with HUD phosphor or CRT effects. |
| Advanced | Bloom Intensity: 0–100 | 70 | Disabled when Bloom is Off; keep its previous value. Zero intensity and Off remain distinct stored states. |
| Advanced | Shadows: Off / Original / Low / Medium / High / Extreme | Medium | Map directly to existing modes 0–5. Low = player stencil; Medium adds mission vehicles; High adds civilian traffic; Extreme adds debris. |
| Advanced | Shadow Opacity: 0–100 | 70 | Disabled when Shadows is Off or Original. Retain enhanced opacity for returning to modes Low–Extreme. Original uses its authored material strength under the proposal below. |
| Advanced | Haze: Off / On (Original) / On (Atmospheric) | On (Original) | Expose the existing original comparison path and current atmosphere through persistent settings, independent of the distance choice. |
| Advanced | Traffic Density: original Low / Medium / High | High | Preserve original population and collision bounds; no new Ultra tier or increase beyond High. |
| Advanced | Lensflare: original Off / On | On | Preserve original visibility and occlusion decisions. |
| Advanced | Animated Textures: original Low / Normal / High / Extreme | Extreme | Preserve all four real authored resource tiers, including current Extreme capability and menu-return repairs. |
| More | HUD: Original / HD | HD | Original selects original artwork/text; HD selects the accepted remaster. Preserve HD phosphor strength 75 as an advanced preference while inactive. |
| More | Menus: Original / HD 4:3 / Recommissioned | Recommissioned | Original uses original artwork/text. HD 4:3 uses HD artwork/text, centered and height-fitted without room/CRT. Recommissioned retains the complete current presentation. |
| More | Unlocked Draw Distance (not recommended): Off / On | Off | On selects the existing finite maximum-distance mode, disables View Depth and remembers its selection for Off. This does not load the entire world or increase traffic caps. |
| More | Racc: Off / On | On | Preserve original Extreme substitutions and document the resulting absence of the sumo-specific replacement. |

“Original menus” still contains the expanded, usable graphics menu: it changes presentation, not access to settings. Text for newly introduced controls needs matching original-style glyph rendering. The settings screen must remain reachable in every presentation mode so users can switch back.

## Preset definitions and ownership

The full table avoids dependence on the user's previous settings when changing a quality tier. The user confirmed HD HUD and Recommissioned menus for Low and above, and original presentation for Original.

| Setting | Original | Low | Medium | High | Extreme |
| --- | --- | --- | --- | --- | --- |
| AA | Off | SMAA | SMAA | MSAA x2 | MSAA x4 |
| Filtering | Nearest | Bilinear (Sharp) | Trilinear | Anisotropic x2 | Anisotropic x4 |
| View Depth | V. Far | V. Far | Further | Further | Further |
| Bloom | Off | Off | On | On | On |
| Shadows | Original | Low | Medium | High | Extreme |
| Haze | On (Original) | On (Original) | On (Original) | On (Atmospheric) | On (Atmospheric) |
| Traffic Density | High | High | High | High | High |
| Lensflare | On | On | On | On | On |
| Animated Textures | Extreme | Extreme | Extreme | Extreme | Extreme |
| HUD | Original | HD | HD | HD | HD |
| Menus | Original | Recommissioned | Recommissioned | Recommissioned | Recommissioned |
| Unlocked distance | Off | Off | Off | Off | Off |
| Racc | Off | On | On | On | On |

The guide's cumulative rule means even **Low retains High traffic and Extreme animated textures**. Consequently these are the user's visual bundles, not a promise of monotonically increasing performance on every scene. In particular, all five preserve the costly original Extreme asset tier. Document this plainly rather than silently lowering traffic or animation quality in Low.

Confirmed ownership: presets change the thirteen fields in this table. Resolution, FOV, V-Sync, Gamma, Bloom Intensity and Shadow Opacity are independent preferences. Initial setup sets them to Desktop / 90° / Off / Normal / 70 / 70. Subsequent tier changes preserve them. A change to a preset-owned field derives Custom unless the whole owned set matches a defined tier; matching it again restores the tier label. Custom cannot be clicked as a separate recipe. Values disabled by another setting are retained rather than reset.

The user confirmed this ownership rule. It avoids a quality change unexpectedly altering the display or brightness. The mockup implements it for review.

## Configuration model and migration

Use one validated graphics-settings object shared by the parser, menu, preset resolver and renderer adapters. Each control has a stable identity, valid range/choices, capability requirement, preset membership, persistence key and apply policy. The UI must read effective settings from that model rather than independently interpreting old CFG bytes.

The [proposed INI (reference)](HISTORICAL-REFERENCES.md#ref-09df8d8dc918) is a complete candidate based on this user's file, retaining unrelated controls, gameplay and diagnostics. It deliberately proposes schema 2 and readable semantic choices. It is not a drop-in configuration for schema 1.

| Menu concept | Proposed authoritative INI keys | Existing translation or migration |
| --- | --- | --- |
| Desktop/fixed output | `Display.ResolutionMode`, `Width`, `Height` | Derive both native game and output dimensions from one selected resolution; eliminate conflicting duplicate size pairs. Retain Fullscreen; derive aspect from the actual drawable. |
| Preset | `Graphics.Preset` | Advisory/derived on read. Explicit field values are authoritative. A stale preset label never overwrites edited values. |
| FOV | `Camera.FOVDegrees`, `HorPlus` | Replace `FOVScalePercent` with a real angle. Legacy scale and debug-FOV overrides are not degrees. The user-selected migration starts at 90°. |
| View range | `Camera.ViewDepth`, `UnlockedDrawDistance` | Translate vanilla values to original selector; Further to V_FAR plus atmosphere scale 1; unlocked to existing finite maximum 8,388,608 units. Store the remembered View Depth independently. |
| V-Sync | `Graphics.VSyncMode` | Import false as Off and true as Double-Buffered; Triple-Buffered needs new validated behavior. |
| AA | `Graphics.AntiAliasing` | Combine `ModernAA` and `MSAASamples` into one enum. |
| Filtering | `Graphics.TextureFilteringMode` | Replace conflicting mode/mipmap/AF switches with six semantic choices. Retire the obsolete boolean and derive sampler state. This user's update selects Trilinear. |
| Gamma, haze, traffic, flare, animation | `Graphics.GammaCorrection`, `Haze`, `TrafficDensity`, `Lensflare`, `AnimatedTextures` | Import the active original GFX1 values once, then explicitly translate into original routines at the appropriate lifecycle boundary. Preserve other profiles and non-graphics CFG content. |
| Bloom | Existing `Bloom.Enabled`, `Strength` | Keep percentage range and existing selective effect. |
| Shadows | Existing `Shadows.Setting`, `OpacityPercent`, `DrawDistancePercent`, `SoftnessPixels` | Keep modes 0–5. Preserve current range 75% and hard edges 0 as advanced settings; menu tiers change coverage, not these hidden preferences. |
| HUD | `HUD.Style` plus retained HD preferences | Replace ambiguous simultaneous switches with one style owner; Original bypasses remastered artwork, vector text and phosphor without destroying saved HD preferences. |
| Menus | `Frontend.Style` | Derive frontend artwork/font/CRT enablement together instead of allowing contradictory Frontend/CRT flags. |
| Racc | Existing `Billboards.Racc` | Keep 0/1 and original animation selection. |

Graphics settings become INI-authoritative after migration. The engine's legacy values are a compatibility projection, not a second competing saved authority. Do not overwrite them every frame. Bridge changes through original initialization/resource selection where needed and prevent the old graphics screen from silently rewriting migrated choices. GPOLICE.CFG remains responsible for unrelated legacy controls and state.

Implement migration transactionally: validate the old INI and active CFG, snapshot both with hashes, produce a candidate, validate all fields, then install after the new executable supports it. A schema-2 file must round-trip without another migration. Reject invalid/duplicate conflicting keys before changing active state, preserve unrelated keys/comments, and detect externally modified files before saving. Use an atomic INI replace; coordinate any legacy compatibility write with a recovery journal so a crash between two files cannot produce an unexplained split configuration.

For this user, migration deliberately selects the confirmed Medium bundle, FOV 90, V-Sync Off and Gamma Normal while preserving current 70/70 intensities, shadow range 75, hard edges, HD phosphor 75 and unrelated settings. Take a recoverable copy first. Do not install the candidate INI on its own while the old executable is active.

## New rendering and presentation work

### Filtering

The current renderer already has nearest, ordinary bilinear, a crisp mode, mipmaps and anisotropy. `src/render/native_render.c` uses linear minification plus linear magnification for bilinear, trilinear minification when mipmaps are present, and nearest magnification for the crisp mode. That is useful machinery, but it does not yet implement six independent user-facing choices.

Proposed precise contract:

- Nearest: original nearest base-level sampling, anisotropy 1, no implicit smoothing.
- Bilinear (Original): conventional bilinear minification and magnification, no mipmaps and anisotropy 1. Its familiar close-up softness is part of this explicitly original choice.
- Bilinear (Sharp): bilinear minification without mipmaps, nearest magnification. This is the proposed crisp close-up interpretation; review moving and oblique surfaces for aliasing and transitions.
- Trilinear: blending between bilinear mip levels for minification, nearest magnification and anisotropy 1. This retains nearby texture edges while treating distant detail.
- Anisotropic x2/x4: the same sharp magnification and mip policy, with exact requested 2×/4× world anisotropy.

UI fonts, HUD atlases, keyed sprites and other explicitly forced-nearest assets retain their own sampling policy. Validate seams, palette/keyed transparency and mip halos. The “Sharp” name is an appearance requirement; acceptance needs close/middle/distant captures and camera motion, not only OpenGL parameter queries.

### FOV, resolution and V-Sync

Compute focal length from the agreed 4:3 reference angle, rather than writing 90 into `FOVScalePercent`. Widescreen uses the equivalent reference width `4 × height / 3`; all supported view-depth selections must receive the same requested FOV. Rebuild the camera projection/frustum coherently. Reconcile keypad debug FOV changes with the displayed effective value without silently saving a temporary debug override.

For resolution changes, enumerate display modes and renderer limits, stage the choice, recreate targets safely, and present a visible keep/revert countdown after OK. A failed change or timeout restores the last working mode. On a later launch where the saved mode is unavailable, use the current desktop mode as requested; if that also cannot initialize, use a documented safe windowed recovery or a clear error rather than loop. Test high-DPI logical versus drawable dimensions and monitor changes. The proposed 15-second confirmation is a recommendation for review.

The existing renderer calls `SDL_GL_SetSwapInterval` with 0 or 1. That establishes the current two-way request, not a selectable third buffering policy. First define and prove what the Linux backend can guarantee: an explicit additional presentation buffer with bounded queueing and synchronization, or a backend-supported mode with verified behavior. Swap interval -1, if available, must not be relabeled Triple-Buffered; it has different semantics. Off/Double/Triple must expose actual support and fail safely. Leave an unsupported option disabled with a concise reason rather than falsely accepting it. A separate portability interface should keep Windows implementation possible without claiming it is tested.

### Haze, shadows and artwork modes

Promote the original-haze developer comparison route into a validated persisted mode. Off, Original and Atmospheric must retain the current player-centered distance fade; choosing the original colored horizon must not resurrect the recently repaired camera-oriented fade. Ensure only one colored-haze path draws, all world materials/alpha effects agree, and the cockpit/HUD remain excluded.

The six shadow categories already exist. Reuse their owner-based inclusion, offscreen tracking, receiver depth and fragment handling. The guide disables opacity for Original, while the current renderer applies configured opacity even to original projection. Proposed new behavior: Original uses the original authored material strength, and the enhanced 70% value is retained for Low–Extreme. Test that distinction explicitly; simply greying the slider would otherwise leave a hidden dependency.

Original/HD/Recommissioned must switch artwork, fonts and presentation as a unit, including frontend cache invalidation. HD 4:3 should fill screen height with proportional side bars where appropriate; no desk or CRT treatment. Recommissioned preserves current room, CRT zoom, loading/movie transitions and graphics-menu input mapping. Changing presentation must not corrupt a partially rebuilt render target or affect gameplay's aspect ratio.

## Apply and cancel lifecycle

Opening the menu snapshots the committed settings into an editable candidate. Row changes and presets edit that candidate. Cancel or Escape restores the opening state and writes nothing. OK validates the complete candidate, capability support and dependencies before committing; on failure the menu retains the editable choice and explains the specific problem.

Classify every field before wiring it. Low-cost parameters may apply at a safe frame boundary. AA/resolution/style changes need target/cache lifecycle handling. Animated texture tiers, gamma-dependent decoded textures and resource-affecting changes need a controlled reload or restart. Initial implementation can defer unsafe mid-mission changes until the next mission/startup, but must say “applies next mission” or “restart required” honestly and retain both pending and effective values. Never discard or automatically reload the user's current mission.

G and F4 remain temporary overrides. The menu should show any effective override separately from saved preferences, so opening the page does not inadvertently persist a debug toggle. While the native settings page owns input, G/F4 must not mutate its staged fields behind its back; resume normal focused-key behavior after close. Holding a key, losing focus and returning must not double-apply a setting. The full menu remains available from the main-menu route; pause-menu reuse is conditional on the safe deferred-apply policy.

## Implementation sequence

1. **Freeze and finalize the contract.** Keep the supplied references, current input hashes and this review package. Settle the remaining review decisions below. Capture the baseline INI, active CFG, executable and focused scene references without disturbing the user's game.
2. **Build the shared settings model and schema-2 migration.** Add data-driven options/presets, validation, semantic translations, comments and rollback. Test this without graphics first. Remove ambiguous setting ownership before adding UI writes.
3. **Prove missing renderer behavior independently.** Add crisp bilinear/trilinear definitions, persistent haze modes and real FOV. Prototype and qualify V-Sync modes. Implement Original opacity behavior and presentation style ownership. Keep any unsupported mode visibly unavailable rather than installing a false label.
4. **Implement the native screen.** Reuse the project's native menu drawing/input patterns with a dedicated graphics-menu module. Add clipping, scroll state, shared hit rectangles, sliders, fixed controls and pending-setting messages. Use guarded integrations; generated game files must remain reproducible, not hand patched.
5. **Integrate safe application.** Add render-target/cache recreation, transactional saving, legacy compatibility writes, restart/deferred behavior and resolution recovery. Verify normal entry, cancel, accept, mission entry, return to menu and next launch.
6. **Run the combination and runtime campaign below.** Fix failures in their owning layer, repeat only affected checks, and retain exact configuration/build evidence. Review appearance in real captures before installing the final visual result.
7. **Install the agreed result and update documentation together.** Move this user's profile to Medium, install the matching schema/executable, and update current graphics, configuration, camera, haze, shadows, HUD/CRT, controls, baseline and documentation index. Record recovery paths and retained limitations. No publication, installers or Windows acceptance are implied.

## Test matrix and acceptance criteria

### Settings and menu logic

Verify every choice, each slider's endpoints and out-of-range input, all five complete preset definitions, derived/nonselectable Custom, returning from a custom mix to a matching tier, disabled-value retention and Original→Medium→Original transitions. Cover duplicate/unknown/malformed legacy input, stale preset labels, schema-1 import, schema-2 idempotence, cancel/no-write, failed writes, interrupted two-file compatibility updates, external edits, and accept/reload equality. Assert that keyboard, audio, gameplay, saves and unrelated INI keys survive migration.

For the interface, exercise wheel/drag/page navigation, focus-follow scrolling, last-row reachability, fixed footer, long values, slider dragging outside the row, CRT-coordinate conversion and clipped hit tests. Cover keyboard and mouse first and the actual controller route when hardware is available. Inspect 4:3, 16:10, 16:9 and 21:9 at representative resolutions, including the user's 3200×2000 output and the smallest supported game output. The conversational mockup's narrow layout is not proof of game support for phone-sized screens.

### Deterministic renderer combinations

| Matrix | Scope | Required observation |
| --- | --- | --- |
| AA × filtering × haze × bloom | 4 × 6 × 3 × 2 = **144** short fixture configurations | Actual sample counts/samplers, render-target lifecycle, correct haze and bloom ordering, no GL errors or stale resources. |
| Shadows × AA | 6 × 4 = **24** configurations | Off/original/player/mission/civilian/debris inclusion, receiver blocking, opacity policy and compositing at every AA mode, including SMAA. |
| Gamma × bloom × AA | 15 × 2 × 4 = **120** configurations | Exact original gamma table and selective emitting-material recognition at dark/normal/bright extremes and intermediate levels. Reuse the existing catalogue integrity regression. |
| Animated Textures × Racc | 4 × 2 = **8** configurations | Actual resource selection, all four tiers, normal rotating sumo behavior where present, no forced raccoon substitution in Extreme. |
| Menu style × HUD style × AA | 3 × 2 × 4 = **24** configurations | Original font/art restoration, centered HD presentation, Recommissioned transitions, gameplay AA bypass in frontend, and independent HUD behavior. |
| V-Sync × AA × resolutions | All supported 3 × 4 × representative 4:3/16:10/16:9/21:9 outputs | Effective mode, bounded buffering, no deadlock/tearing claims based only on a requested value, and correct failure/revert behavior. Unsupported cases are recorded as such. |

These matrices overlap and can share fixtures. They are planned coverage, not tests already passed by this proposal. Add pairwise coverage across the remaining discrete settings to catch cross-feature dependencies, while explicitly retaining high-risk multiway cases: SMAA + atmospheric haze + bloom + Extreme shadows; MSAA4 + gamma extremes + animated Extreme; unlocked range + High traffic + debris; and every presentation style after resolution recovery. Pairwise coverage is not exhaustive proof of the complete Cartesian product.

### Private gameplay, transitions and performance

Use copied saves/settings, private offscreen rendering, hardware-free silent audio, bounded runtimes and owned-process cleanup. Preserve original assets and the user's live game. Mission 4 covers traffic, billboards, atmosphere and the first-gate scene; add a combat scene with explosions/debris, original-colored regions such as Missions 1/2, and Mission 35 for a different Extreme resource set. Use reproducible camera positions or suitable recordings, noting their resolution/difficulty limitations.

Run each preset through menu→loadout→flight→pause→return to menu→another mission→quit. Add repeated Extreme/Medium resource-tier transitions and a longer soak for the recent dependency-copy exhaustion failure. Test repeated AA/size/style changes, alt-tab/focus return, viewport resize, fresh launch, missing display mode, failed allocation, and cancellation. Verify loaded resources and observable settings after restarting, not just the INI text. No full-campaign or other-driver acceptance follows from these selected scenes.

Compare SMAA against Off/MSAA on thin buildings, shadow edges, rotating adverts, alpha/keyed effects, bloom lights, haze gradients and HUD/cockpit edges. Use matched captures and camera movement: edge smoothing must not introduce persistent blur or miss newer effects. For filtering, inspect nearby lettering/texture pixels, oblique roads, distant detail and mip transitions.

Measure CPU frame time, GPU frame time, median and 95th percentile total frame time, memory/resource counts and sustained behavior after warmup. Use the same mission, position, output and scene activity, alternate comparison order, and record backend/driver and effective settings. Report isolated-pass cost separately from complete frame cost. The FPS shown in the user's screenshot is not a controlled benchmark. V-Sync evaluation additionally needs actual presentation cadence and visible testing where offscreen/compositor behavior cannot establish scanout or input latency.

## Review decisions still proposed

No unanswered question blocks this plan or mockup. Before implementation, confirm or amend these recommended details:

1. “Bilinear (Sharp)” uses bilinear minification and nearest magnification, and Trilinear/AF preserve that sharp magnification.
2. Original shadows ignore the stored enhanced opacity and retain their authored appearance; the disabled enhanced value is remembered.
3. The menu applies staged changes with OK, Cancel discards them, and resolution changes use a 15-second keep/revert dialog. Unsafe mid-mission changes defer with an explicit status.

These are concrete design proposals for review, not extra controls silently added to the user's guide. Unsupported triple buffering remains an engineering capability question and must be resolved by implementation evidence.

## Source pointers and review evidence

Current implementation facts were checked against [graphics options](GRAPHICS-OPTIONS.md), [native configuration](NATIVE-CONFIG.md), [projection](NATIVE-PROJECTION.md), [world options](NATIVE-WORLD-OPTIONS.md), [player-centered distance](PLAYER-DISTANCE-20261107.md), [haze](HAZE-LENSFLARE.md), [shadow settings](SHADOW-SETTINGS-20261103.md), [SMAA](NATIVE-SMAA.md), [menu-return repair](MENU-RETURN-CRASH-20261107.md), and [font preservation](FONT-RECONSTRUCTIONS.md).

Implementation touchpoints include `src/config.c`, `src/config_schema.inc`, `src/main.c`, `src/mouse_menu.c`, `src/projection.c`, `src/world_options.c`, `src/camera_tools.c`, `src/render/native_render.c`, `src/render/native_session.c`, `src/render/native_smaa.c`, `src/render/frontend_art.c`, `src/render/frontend_cache.c`, `src/render/crt_renderer.inc`, `src/render/menu_fonts.inc`, `src/render/native_haze.c`, `src/render/haze_pass.inc`, `src/render/bloom_pass.inc` and `src/render/shadows/`. The exact new native module boundary should follow ownership established during implementation.

The [review input hashes (reference)](HISTORICAL-REFERENCES.md#ref-a3c8423bf6e5) identify the supplied document/screenshot and checked live settings/executable. Review validation is recorded in [review checks (reference)](HISTORICAL-REFERENCES.md#ref-d57ef537f0d3). Browser visual inspection of the local preview was blocked by browser URL policy; the plan does not claim a visually verified browser capture or any new gameplay test. No game process was launched for this planning task.

Recovery from this review is simply removal of the newly created review files and their documentation links. Future implementation rollback must restore the matched pre-change executable/schema-compatible INI and only the changed legacy graphics fields, preserving subsequent unrelated preferences and campaign progress.
