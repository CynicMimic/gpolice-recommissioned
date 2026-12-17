# Graphics Setup

**15 December 2026 · Effects: missiles in flight.** At **Low** every missile now leaves a thread that lingers along its path, sheds sparks, has a wide halo around its flame and bolt, and the lens flare discs are drawn smooth; at **Medium** its flame and bolt head also carry the glare and it lights the walls and ground it passes. The Rockets' pink engine glow is a mesh too. The row, its three values, its help line, the presets and the greyed-out Medium on the legacy renderer are unchanged, and **Original** still draws the original effects. [What they look like](WEAPON-EFFECTS.md#flight)

**13 December 2026 · Effects covers three more weapons (installed on 14 December 2026 at 09:08).** At **Low** and **Medium** the row now also draws the hypervelocity, Firestreak and Starburst missiles (MIS-HYP, MIS-FIRE, MIS-STAR) as 3D shapes. The row, its three values, its help line, the presets and the greyed-out Medium on the legacy renderer are unchanged, and **Original** still draws the original effects. [What they look like](WEAPON-EFFECTS.md)

**13 December 2026 · Effects: Original, Low, Medium.** The row directly below Animated Textures is now **Effects**. **Original** draws the original effects. **Low** draws the fire of Mission 1's weapons (Cannon, Rockets, IR missile) as animated 3D shapes in the original colours, stronger than the original's, with sparks, embers, hot spots and a missile trail. **Medium** adds a wide glare around the hottest parts and light cast on the surroundings. It is saved as `[Graphics] Effects = original|low|medium` and applies at once when the page is accepted, also during a mission. Low works on every renderer. **Medium needs the full renderer: on the legacy renderer it is greyed out and skipped**, and a settings file that says `medium` runs as Low there, with a log line. The Original preset sets Original, the Low preset Low, and Medium, High and Extreme set Medium (Low on the legacy renderer). Its help line reads “Low draws weapon fire as animated 3D shapes with sparks and trails. Medium adds glare and cast light.” The earlier key `WeaponEffects` is still read. Built and checked on 13 December 2026 in scripted flights and installed in both players at 17:56 that day; committed on 14 December 2026; not yet play-tested. [Effects](WEAPON-EFFECTS.md#setting)

**13 December 2026 · Weapon Effects** *(the first form of the row above, in the players installed at 14:08; renamed and extended the same day)*. A new row directly below Animated Textures chooses how weapon fire is drawn: **Original**, or **Remastered**, which draws the fire of Mission 1's weapons (Cannon, Rockets, IR missile) as animated 3D shapes in the original colours. It is saved as `[Graphics] WeaponEffects = original|remastered` and applies at once when the page is accepted, also during a mission. Every renderer and OpenGL version can draw it, so the row is never greyed out. The Original preset sets Original; Low, Medium, High and Extreme set Remastered. Its help line reads “Remastered draws weapon fire as animated 3D shapes in the original colours.” Installed in both players at 14:08 on 13 December 2026; committed on 14 December 2026. [Weapon effects](WEAPON-EFFECTS.md#setting)

**13 December 2026 · Blur Mode defaults to Remastered.** A settings file without a `BlurMode` line now gets **Remastered (Beta)**, as Weapons of Justice already did. The row, its choices and its greying out below OpenGL 3.0 and on the legacy renderer are unchanged, and presets still keep it. [Flight blur (reference)](HISTORICAL-REFERENCES.md#ref-352266561480)

**11 December 2026 · Blur Intensity.** A slider directly below Blur Mode sets the length of Remastered's trails from 10 % to 100 %, saved as `[Graphics] BlurIntensity` (default 100). 100 % is the strongest: twice the 10 December 2026 blur, which is now 50 %. Its help line reads “Remastered trail length; 100% is strongest. Remembered while Blur Mode is Off.” It is greyed out, keeping its value, while Blur Mode is Off and on the legacy renderer. The Preset help now reads “Preserves resolution, blur, FOV, V-Sync, gamma, intensity and opacity sliders.” Presets do not change it. [How it works (reference)](HISTORICAL-REFERENCES.md#ref-62a9d476667a)

**10 December 2026 · Blur Mode.** The row, its choices and `[Graphics] BlurMode = off|remastered` are unchanged; Remastered now selects the speed-scaled flight blur shared with Weapons of Justice. Its help line reads “Blur grows with flight speed; cockpit, HUD and craft stay sharp. Modern renderer.” It is still greyed out on the legacy renderer. A settings file that asks for Remastered there draws as Off and logs `[shutter] Remastered flight blur needs the OpenGL 3.0 renderer; …` once. [Flight blur (reference)](HISTORICAL-REFERENCES.md#ref-03a41be948f6) · [Menu schema](../src/graphics_settings.c)

Graphics Setup is the native, scrollable graphics menu for **G-Police:
Recommissioned**. It replaces the original graphics page while retaining the
original entry, background-resource ownership and return-to-options cleanup.
The design follows the supplied graphics guide and the decisions recorded in
[the approved plan](GRAPHICS-MENU-PLAN-20261107.md).

The page is 464 by 364 logical pixels at (88,100) on the original 640 by 480
canvas. The original background's Graphics Setup title stays visible above it.
The panel is neutral black at 128/255 opacity (about 50%), matching the
translucent appearance of the original Control Setup reference; it has no duplicate title, branding, top
rule, option-description footer or control legend. Preset and Cancel/OK stay
fixed, with nine settings rows and a proportional scrollbar between them.
Display, Advanced and More are centred 19-pixel headings, with 32-pixel breaks
between groups. Setting labels stay left aligned. Values are centred between their arrows; a
slider and its numeric value are centred together. The controls use the same
recreated interface glyphs as the earlier graphics menu, including their native
widths, spacing and baseline. Section headings enlarge that same face.

## Controls and saving

Use Up/Down or the controller D-pad to select a row and Left/Right to change it.
Home/End select Preset/OK; Page Up/Page Down move nine rows. Mouse movement
highlights the row under the target cursor, including Cancel and OK. The left/right arrow hit areas change settings by one step. Numeric sliders
also accept a click on their track or a click-and-drag. Dragging stays with the
starting slider when the cursor leaves its row, and clamps to its limits.
Releasing the button or losing focus ends the drag. Disabled sliders ignore
clicks and drags. Clicking a label or value only selects the row. Both keyboard and mouse changes stop at
limits, with the unavailable direction drawn grey. Disabled dependent controls
have both arrows grey. Resolution proceeds from Desktop through the sorted
supported modes without wrapping. Custom is a derived preset; either arrow
selects Medium, then the five named presets follow their normal bounds.

The wheel scrolls and the scrollbar can be dragged. Enter/A activates Cancel/OK;
Escape/B or one click on Cancel discards the candidate. One click on OK applies
and saves, then returns to Options without a second acknowledgement. A display
mode change still requires the separate Keep/Revert decision. Errors appear in
a temporary notice instead of a permanent description footer.

Input is gated until the activation key is released, and focus changes clear
pending input. The input owner preserves the original relative-mouse capture policy
and hides the system pointer. The page reads the original menu cursor position
after its normal DirectInput update, so entering Graphics Setup does not switch
to desktop pointer acceleration or a different movement scale. The original
32×32 target resource has a 16-pixel centre hotspot; drawing and hit testing use
the same logical coordinates. The final CRT presentation transforms both together. Its earlier OEM draw is suppressed only while the page owns that
resource, preventing a stale second cursor beneath the transparent panel.
Closing restores the prior cursor/capture policy and returns the cursor position
to the original menu. Mouse scrolling does not follow keyboard selection;
keyboard navigation brings its selected row back into view.

Edits are staged in a separate configuration. Moving a control does not change
live game state. At OK, the completed-frame callback validates renderer
capabilities, applies settings, and writes the INI atomically. A conflicting
external edit or failed write rejects the save and restores the prior runtime
settings. Comments and unrelated INI edits survive. A display change first
opens a 15-second Keep/Revert prompt; timeout, Escape/B or focus loss reverts it.
No mission is automatically reloaded or discarded.

The graphics page is a frontend screen. Renderer, FOV, distance, shadows,
bloom, haze, HUD and menu presentation can change without restarting the
process. Gamma, traffic and animated-texture resource selection are committed
for the next mission load; saving does not interrupt a mission to reload them. Manually editing
the INI outside the game still requires a new launch to load those edits.

## Settings and defaults

New installations use Medium; subsequent user choices are preserved. Six personal preferences are independent of
presets: resolution, FOV, V-Sync, gamma, bloom intensity and shadow opacity. Display FPS is also preserved as an independent preference.
Changing them does not turn a matching quality preset into Custom.

| Control | Choices / range | Medium |
| --- | --- | --- |
| Resolution | Desktop and enumerated display modes, at least 640×480, at most 8192×8192 | Desktop |
| [Blur Mode (reference)](HISTORICAL-REFERENCES.md#ref-dcbc540f5793) | Off or Remastered (Beta), modern renderer. Since 10 December 2026 Remastered blurs with flight speed and keeps the cockpit, HUD and player's craft sharp. | Off |
| [Blur Intensity (reference)](HISTORICAL-REFERENCES.md#ref-62a9d476667a) | Since 11 December 2026: 10–100 %, the length of Remastered's trails. Greyed out while Blur Mode is Off and on the legacy renderer. | 100 % |

| Field of View | 70–90 horizontal degrees at a 4:3 reference aspect | 80 |
| V-Sync | Off / On | Off |
| Anti-Aliasing | Off, SMAA, MSAA 2×, MSAA 4× | SMAA |
| Texture Filtering | Nearest, Bilinear (Original), Bilinear (Sharp), Trilinear, Anisotropic 2×/4× | Trilinear |
| Gamma Correction | −4 through Normal through +10 | Normal |
| View Depth | Near, Mid, Far, V. Far, Further | Further |
| Bloom / Intensity | Off/On; 0–100% | On; 70% |
| Shadows / Opacity | Off, Original, Low, Medium, High, Extreme; 0–100% | Medium; 70% |
| Haze | Off, On (Original), On (Atmospheric) | On (Original) |
| Traffic Density | Low, Medium, High | High |
| Lensflare | Off/On | On |
| Animated Textures | Low, Normal, High, Extreme | Extreme |
| [Effects](WEAPON-EFFECTS.md#setting) | Since 13 December 2026: Original, Low or Medium. Low on every renderer; Medium greyed out on the legacy renderer. Applies at once. | Medium |

| HUD | Original, HD | HD |
| Menus | Original, HD 4:3, Recommissioned | Recommissioned |
| Unlocked Draw Distance | Off/On; not recommended | Off |
| Display FPS | Off/On; gameplay only, fixed pixel size | On |

Bloom intensity is disabled but remembered while Bloom is Off. Enhanced shadow
opacity is disabled but remembered for Off and Original; Original receives its
authored opacity rather than the enhanced opacity slider. *(10 December 2026.)*
Medium, High and Extreme also shade the inside of the cockpit when a caster is
above the player ([cockpit shadows](SHADOWS.md#cockpit-shadows)). The legacy
renderer requests the stencil buffer this needs at launch, so after raising
Shadows from Off, Original or Low to Medium or above there, restart for cockpit
shadows; until then only they are skipped, with a log line. Unlocked Draw Distance
disables and remembers View Depth. Its maximum is finite, 8,388,608 engine units;
it neither loads the whole world nor increases original region/traffic budgets.
Further retains the checked atmosphere-scale-1 distance extension.

FOV defaults to 80° and is capped at 90°. Its menu value shows the number alone,
without a degree suffix. Old INIs containing 91–100° are
read as 90° and adopt that value on the next explicit save. The 4:3 horizontal
baseline remains Hor+: wider screens reveal more on the sides at fixed vertical
framing. At 80°, the 640×480 focal length is 381 pixels.

FOV derives a focal length from `reference_width / (2 × tan(angle / 2))`.
Reference width is four-thirds of the viewport height on wide screens. At 90°,
640×480 produces a focal length of 320, 1280×720 produces 480, and 2560×1080
produces 720. This keeps vertical framing stable while wider screens show more
at the sides. The existing debug camera remains a session override.

## Presets

The [8 November before-and-after report](TRAFFIC-SHADOW-4K-20261108.md) compares full-density traffic, shadow costs and all three haze modes on every named preset at 3840 × 2160.

The [11 December frame-rate measurements](FRAMERATE-4K-1080P-20261211.md) step from every option at maximum down through these presets at 1920 × 1080 and 3840 × 2160, and give each option's cost. In the city the frame rate follows the number of faces drawn, so View Depth, Unlocked distance, Full Detail and `GroundDetail` cost most. Further against Very Far is the whole Medium-to-Low step. At 4K, SMAA costs more GPU time than 4× MSAA, so Medium and Low run slower than High and Extreme in open views.

The [9 December traffic density report](TRAFFIC-PERFORMANCE-20261209.md) measures what each Traffic Density setting costs in four flight states. It covers every shadow tier at 640 × 480, 1920 × 1080 and 3840 × 2160, and describes the exact lookup changes that made High traffic cheaper. The setting, its choices and its default are unchanged.

For frame times on the Mint GTX 1660 SUPER at 3840 × 2160, including forward flight and one-option comparisons for each preset, see the [mission 4 performance measurements](GRAPHICS-PRESET-PERFORMANCE-20261107.md).

| Setting | Original | Low | Medium | High | Extreme |
| --- | --- | --- | --- | --- | --- |
| AA | Off | SMAA | SMAA | MSAA 2× | MSAA 4× |
| Filtering | Nearest | Bilinear (Sharp) | Trilinear | AF 2× | AF 4× |
| View Depth | V. Far | V. Far | Further | Further | Further |
| Bloom | Off | Off | On | On | On |
| Shadows | Original | Low | Medium | High | Extreme |
| Haze | Original | Original | Original | Atmospheric | Atmospheric |
| HUD | Original | HD | HD | HD | HD |
| Menus | Original | Recommissioned | Recommissioned | Recommissioned | Recommissioned |
| Effects *(13 December 2026)* | Original | Low | Medium (Low on the legacy renderer) | Medium (Low on the legacy renderer) | Medium (Low on the legacy renderer) |

Every preset has High traffic, lensflare On, Extreme animated textures and
unlocked distance Off. Low intentionally inherits High traffic and Extreme
animations from the cumulative user guide. Custom is derived by comparing the
preset-owned controls; it is not a sixth preset to apply. Selecting a named
preset replaces those controls and preserves the six independent preferences.

Animated-texture tiers retain their original artwork and substitutions. The
optional Racc replacement, its menu control, INI key, embedded pixels, generator
and runtime rotation selector were removed at the user's request. The original
billboard textures and animation remain. The supplied source portrait survives
only in the recovery snapshot, outside the game assets.

Display FPS is the last control under More. It uses `Overlay.ShowFPS`, preserves
the existing On preference, and remains independent of every quality preset.
The white counter appears only in gameplay with the HUD visible; menus, pause,
loading and movies suppress it. Its nominal text cells are 24 physical drawable
pixels high with an 8-pixel inset, independent of game resolution, window scaling
or HUD style. See [FPS ownership and validation](NATIVE-FPS.md).

## Rendering and resource ownership

Nearest uses base-level nearest sampling with anisotropy 1. Bilinear (Original)
uses linear minification and magnification without mipmaps. Bilinear (Sharp)
uses linear minification and nearest magnification without mipmaps. Trilinear
blends bilinear mip levels while retaining nearest magnification; AF 2× and 4×
add anisotropy to that same policy. Explicit nearest-only HUD/font resources
keep their own sampling policy when world filtering changes.

AA transitions first test an actual multisample allocation. A driver that
substitutes four samples for a request of two is rejected instead of silently
changing the selected mode. SMAA resources are opened once per GL context and
retained for subsequent Off/SMAA/MSAA switches. Frontend rendering remains
single-sampled. Texture sampler updates preserve registered resource handles.

Original haze keeps the original colour overlay; Atmospheric uses the native
height-dependent colour integration. Both retain the native radial distance
fade. Off removes colour haze while retaining distance fading. The original
horizon routine still executes its state changes in every mode; only its draw
is suppressed when the native atmospheric pass replaces it.

Menu/HUD switching uses a completed-frame resource refresh. The frontend loads
and validates the replacement master pack before releasing the previous one.
Menu and HUD font/art selectors are changed, then the engine texture cache
rebuilds uploaded images from its own retained TEX descriptor, palette and bitmap
copies. It does not reopen original archive resources after a mission, when
that loader may be unprepared. Registration identities remain stable; each
replacement GPU image is created before its previous image is released. Staged
textures that have never been uploaded are left lazy. These indexed source
copies belong to the corresponding texture identity and are freed on identity
replacement, removal or cache destruction. Allocation/upload failure retains the
previous image and lets the settings transaction restore the prior style. See
[the refresh failure and validation](GRAPHICS-REFRESH-20261107.md). The CRT compositor can be enabled/disabled on the same GL
context. HD 4:3 keeps the HD art/fonts without the CRT presentation; Original
uses the original art/fonts/HUD path. The new settings controls remain readable
using the reconstructed interface font.

Original background assets store red in the low five bits and blue in the high
five bits (BGR555). The native decoder now follows the original upload loop's
channel routing; the previous reversed interpretation made Original menus red.
This repair changes decoding, not source artwork or the HD master pack. The
original executable loop is the independent reference for all 65,536 possible
source words; see [the refinement report](GRAPHICS-MENU-REFINEMENT-20261107.md).


Settings application is attached to `gp_native_engine_end` after scene ownership
is released and `gp_render_end` succeeds. The host presentation hook may run
inside a frame and is therefore unsuitable for resource reconfiguration.

### V-Sync Off / On

The requested menu now exposes only Off / On, saved as `VSyncMode=off|on`.
The current SDL OpenGL window is double buffered. Off requests swap interval 0;
On requests interval 1, synchronising swaps with refresh. An unsupported On
request rejects the transaction and retains the prior settings.

This backend does not own an explicit three-buffer presentation queue. SDL's
[swap-interval API](https://wiki.libsdl.org/SDL2/SDL_GL_SetSwapInterval) controls
swap timing; its [GL attributes](https://wiki.libsdl.org/SDL2/SDL_GLattr) expose
single/double buffering, not an independently selectable three-image queue.
Driver/compositor buffering can differ from the application request. Adaptive
V-Sync and three intermediate render textures would not prove a triple-buffered
display queue. No triple-buffer mode is offered or claimed.

## INI contract and compatibility

`ConfigVersion=2` introduces semantic controls such as `AntiAliasing=smaa` and
`TextureFilteringMode=trilinear`. The parser derives the legacy runtime fields
rather than permitting a hidden nearest-plus-AF combination. Explicit semantic
controls are authoritative; `Graphics.Preset` is an advisory saved label and the
menu computes the displayed label from actual settings.

Schema 1 remains readable except for the removed `[Billboards]` section, which
now reports an unknown-section error; remove that section when importing an old
profile. The installed profile and current template contain no such section. Opening a schema-1 profile makes a candidate
with representable legacy settings; saving upgrades it to schema 2. Unsupported
old combinations are normalised to the listed choices. The user's installed
profile is explicitly switched to Medium, not retained as a legacy Custom
profile. The original `GPOLICE.CFG` still owns unrelated original options; the
schema-2 graphics values are projected into the original graphics bytes after
its reader runs and after a successful menu save. No broad rewrite of the save
profile or saved games is required.

An executable first run without an adjacent INI creates a Medium schema-2 file
with exclusive creation. The regular launcher can also install the tracked
schema-2 template. Desktop is resolved using the actual display. A missing or
failed fixed display mode falls back to Desktop before mission viewport setup.
The enumerated mode list deduplicates refresh rates and sorts by pixel area.

## Maintenance, validation and recovery

`src/graphics_settings.c` owns row definitions, presets, labels, dependencies and
schema migration. `src/config.c` resolves semantic settings. The native page in
`src/graphics_menu.c` owns candidate/accepted state, input, presentation and the
save/display transaction; `src/main.c` connects accepted settings to renderer,
projection, world and resource owners. `scripts/integrate_graphics_menu.py`
checks the exact original callback seams and is part of `scripts/lift.sh`.
The original executable identity remains unchanged.

The focused test and capture record is
[the dated implementation report](GRAPHICS-MENU-20261107.md) and
[menu refinements](GRAPHICS-MENU-REFINEMENT-20261107.md). They separate model,
GPU and game coverage; these checks do not establish all missions, physical
controllers, every monitor/compositor or Windows acceptance.

The frozen recovery snapshot is `local/graphics-menu-20261107/baseline/`, with
621 copied pre-task files and a SHA-256 manifest. Restore only files owned by
this menu task when rolling back; the checkout contained unrelated work before
this change. Restore the frozen executable and its matching schema-1 INI as a
pair. Do not feed the new schema to an older executable. Saved games and source
media are outside the changes in this implementation.

The refinement recovery snapshot is `local/graphics-menu-refinement-20261107/baseline/`;
its manifest identifies the saved pre-refinement files. The refinement preserves
the current user INI, including any settings changed since Medium was installed.
