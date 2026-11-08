# G-Police reconstructed lettering and native menu rendering

The reviewed menu lettering and interface fonts are saved under [assets/fonts](../assets/fonts/README.md) so later work can start from the final editable versions. The original request was to redraw low-resolution game lettering at higher resolution without enlarging the screenshots. Both packages build fresh vector outlines and render transparent PNGs from those outlines. They are visual reconstruction bases, not recovered original commercial font files.

## Which files to use

Use [main-menu lettering v3 (reference)](HISTORICAL-REFERENCES.md#ref-fd5855f5562e) for the heavy silver A–Z options such as NEW MISSION and TRAINING. The complete archive has 26 SVG glyphs, 1024-pixel-high transparent glyph PNGs, five 4096-pixel-wide labels, TTF and WOFF, a build script, native-size word extracts and validation. [Preview the final alphabet (reference)](HISTORICAL-REFERENCES.md#ref-cc8b29f816b4) or [inspect the B/J revision (reference)](HISTORICAL-REFERENCES.md#ref-213992f830f5). The TTF is plain monochrome; the SVG and PNG exports carry the silver gradient, keyline and shadow. The smaller [TTF archive (reference)](HISTORICAL-REFERENCES.md#ref-7684ce7b9ddf) is for font installation only.

Use [interface fonts v4 (reference)](HISTORICAL-REFERENCES.md#ref-63b311602bfa) for briefing, settings, map, HUD, FPS and related atlas lettering. It contains nine scalable faces, 497 drawn glyphs, individual SVG/PNG glyphs, specimens, source extracts, provenance and a portable rebuild. [Preview all nine (reference)](HISTORICAL-REFERENCES.md#ref-c943935b0401). The [TTF-only archive (reference)](HISTORICAL-REFERENCES.md#ref-faea30cdc048) is a smaller starting point. Eight faces provide an A–Z basis; the segmented HUD face contains digits. Small and large Kim and Maz atlases are treated as size partners.

## Evidence and design status

The menu screenshot and original word fragments support 19 capitals. B, F, J, K, X, Y and Z are inferred designs. In the final v3 revision, B has a fuller rounded lower bowl and counter; J has a shorter cap and returning hook, so it reads differently from T. A previous user-marked N gap is retained. The user kept this fuller B after briefly considering a more symmetrical version; no symmetry edit was made. The remaining 24 letter contours and original source extracts were checked unchanged from menu v2.

The interface package draws from the original alpha1/caps1, ftype4, Kim/Maz and related TEX atlases and from the native project's FPS vector segment source. The MISSION heading word is painted into the current background, so only M, I, S, O and N are directly evidenced; the rest of its alphabet is inferred. Angular Tall and Angular Test are related-style bases with active use and independent full-alphabet recovery unconfirmed. The source &/@ placeholder blocks were not claimed as recovered punctuation. Read the manifest, `asset-usage.tsv`, each pack's README and `SECOND-PASS-REVIEW.txt` inside the complete archives for per-face coverage and limits.

## Ownership, rebuilding and use

The archives in `assets/fonts/` are the project's preserved copies. `SHA256SUMS` records the exact archive and preview bytes. To edit a font, unpack its complete archive into a separate working directory and follow its `build-tools/` instructions; retain the saved zip as a return point. The menu pack is rebuilt from its 26 geometric paths. The interface pack rebuilds from its bundled paths and original extracts. Do not enlarge native source tiles to manufacture high-resolution glyphs.

The native menu renderer now loads the derived [GPoliceMenuFonts.bin (reference)](HISTORICAL-REFERENCES.md#ref-a04f99aa9d64) pack. The preserved archives remain unchanged. The metallic v3 face replaces the original tiled words, and Interface Condensed plus Briefing Wide v2 replace the four active menu character atlases. All strings that use those atlases inherit the new lettering, including settings, save/load lists, Training and mission briefing/loadout text. Original strings, character advances, hit boxes, colours and highlight animation remain authoritative.

This integration does not replace scenery lettering painted into the supplied high-resolution backgrounds, the game logo, non-text arrow/bar icons, gameplay HUD or the already vector-rendered outer FPS counter. It does not claim that the uncertain-use Angular Tall/Test faces are active menu fonts.

## Checks performed

The final menu and interface archives passed ZIP integrity checks, font load and render checks, character coverage and transparent PNG margin checks. Menu v3 TTF/WOFF outlines and side bearings passed; all menu glyphs were rebuilt in a separate folder and compared with the delivered glyph exports. The interface v2 portable rebuild succeeded in a separate folder; its nine TTF/WOFF pairs and source extracts were checked. An independent subagent reviewed both final revisions visually against the retained game references. These are offline artifact checks, not live-game integration or exact bitmap-spacing acceptance.


## Native implementation — 2026-11-04

The game retains a logical 640 by 480 interface while the renderer draws to the
physical display and then applies the CRT treatment. Enlarging the original
font pixels would preserve their block edges. Instead, the builder uses the
reviewed font packs' independently reconstructed, vector-rendered glyph PNGs.
Metallic word tiles are rendered at eight times the original texture resolution;
the four character sheets are rendered at sixteen times resolution. This is
source detail beneath the existing 480-line CRT treatment, not a change to the
CRT line count or menu camera.

[scripts/probe_menu_glyphs.py](../scripts/probe_menu_glyphs.py) executes bounded
copies of the original lifted text routines 43AC44 and 424EF8 with observed draw
callbacks, yielding the original atlas rectangles. The checked-in
[layout table (reference)](HISTORICAL-REFERENCES.md#ref-e9ea6916c0b0) records those results.
[scripts/build_menu_fonts.py](../scripts/build_menu_fonts.py) reads the owned
OEM archives without modifying them. It places fresh vector glyphs using shared vertical metrics and advance widths, and assembles each of the fourteen metallic word fragments before
splitting it at the original 31-pixel tile boundaries. The atlas retains non-text
symbols outside replaced character rectangles. Word spacing, character advances
and destination geometry remain in the original text routines.

The OEM prepares metallic palettes by lifting zero components of opaque colours
to four in decoded eight-bit RGB. The builder reproduces that preparation for
identity matching. Initial testing identified this difference: an unadjusted
archive identity replaced the character sheets but missed the metallic words.
The final pack matches the prepared pixels, not an assumed runtime resource ID.

[src/main.c](../src/main.c) locates the optional pack beside the other native
artwork. [menu_fonts.inc](../src/render/menu_fonts.inc) validates its signature,
record count, dimensions, lengths and total size before exposing any entries.
The complete pack is held once in process memory (about 61 MB). At original
texture registration, [engine_texture.c](../src/render/engine_texture.c) compares
the decoded image's exact 64-bit identity and dimensions with the pack. Only
matching text receives larger GPU pixels. Original logical texture dimensions,
flags, resource ownership and UV coordinates are preserved. There is no font
rasterization, file read or pixel hash in the per-frame draw path.

Metallic v3 glyphs already include a smooth keyline and shadow. The original
word owner also stores a separate low-resolution shadow in the adjacent
twelve-byte resource slot. A positively matched replacement face suppresses
that paired old shadow using a shared transparent texture; otherwise its block
outline would remain visible behind the new letters. Selection happens when the
texture is requested, so face/shadow registration order does not matter.
Suspension, recreation and cache destruction release that shared GPU texture
with the other resources.

A missing or invalid pack falls back to the original lettering. It is independent
of the CRT enable switch: disabling the monitor effect retains sharp menu text.
No INI or save format changed. Removing the derived pack and restarting restores
the original lettering; the dated local baseline also retains the prior binary.
The source archives and ordinary user configuration remain preserved.

### Rebuilding and checking

Run the layout probe with an output directory under local, then compare its
glyph-rects.json with assets/fonts/menu-glyph-layout.json. Rebuild the font pack
with build_menu_fonts.py using --data local/oem-v1.19.2-game-data,
--rects assets/fonts/menu-glyph-layout.json and --output pointing to a separate
candidate file. The builder reads only the reviewed archives under assets/fonts;
it does not require system font installation or download fonts.

The manifest records fourteen word fragments, exact atlas character coverage,
entry count and pack hash. The complete pack contains 99 replacements, including the mission-heading digits, fifteen numbered bevelled buttons, Training heading and startup speed-evaluation text. These extra textures use Mission Heading and Interface Condensed; their source rectangles follow the original 425B0C and 425782 draw code. Menu font tests cover pack bounds, missing/invalid
input, exact identity matching, dimensions and cleanup. Existing texture,
bitmap-text and CRT geometry checks remain applicable. Dated runtime evidence
and known coverage limits are in [the integration record (reference)](HISTORICAL-REFERENCES.md#ref-ae7935dd393c).
Visual checks establish the named menus and resolutions, not every campaign
string, every GPU driver or Windows. The finite atlas resolution is ample for
the tested displays but is not an unlimited-resolution vector text renderer.

### Validation outcome

The installed build is recorded in the integration evidence. Eleven focused CTests passed, including missing/invalid pack fallback, exact matching, paired-shadow selection through both lookup paths, original dimensions and GPU cleanup. The original-code probe reproduced 156 glyph requests and the pack rebuilt byte-for-byte. Preserved font archive hashes and the ordinary INI were unchanged. Private silent runs checked main menu, Options, Sound Setup, Training, Load Mission, briefing, loadout and pause across 3200×2000 at 120 Hz, 1920×1080 at 60 Hz and 1024×768 at 60 Hz. The final small-screen run covered Options and Sound Setup; mission gameplay/pause used the preceding 94-entry pack before the additional numeral and heading textures were included. All owned test game and audio processes were cleaned up. These checks do not certify every campaign string or the supplied background lettering as newly redrawn.


## Font repairs — 2026-11-04, third pass (superseded placement)

The user reported a clipped V, overly thick lowercase i, uneven settings and CONTINUE baselines, and disconnected briefing T top strokes. Interface v3 repairs the editable geometry and regenerates the TTF, WOFF, SVG, PNG and specimen outputs. The previous v2 archives remain intact. THIRD-PASS-REVIEW.txt inside v3 describes the corrections; earlier review notes and the external v2 overview are historical.

The earlier native builder cropped each glyph to its own ink and stretched it to the original bitmap bounds. This exaggerated narrow letters and reproduced inconsistent vertical positions. The replacement now renders the source vector paths directly, with a 12-source-pixel cap height, a shared baseline and preserved lowercase ascenders and descenders. Original capitals and numbers are drawn one pixel lower by the game, so the atlas places their ink one pixel higher than lowercase ink. Original advances, menu positions and input remain unchanged. Lowercase i is also narrowed by 20 percent in the editable source itself.

The capital V and W source rectangles overlap by one original pixel. Previously clearing W erased V's right arm. All replacement cells are now cleared before drawing; the shared strip stays blank for both neighbours, and glyphs fit within their exclusive area. This avoids both clipping and neighbouring ink leaking through the original texture coordinates. Briefing T's two separated top segments are joined into one continuous stroke in the font source.

The build now needs CairoSVG alongside Pillow. The source pack's portable rebuild additionally uses Shapely and fontTools. scripts/check_menu_font_metrics.py checks capital/baseline planes, lowercase i width, the connected T design and the V/W guard strip. The source audit passed for nine TTF/WOFF pairs and 495 glyphs, with original extracts unchanged; eleven focused CTests passed. Private silent tests visually checked Graphics Setup at 3200×2000/120 Hz and mission 2 briefing/CONTINUE and loadout at 1920×1080/60 Hz. Owned game and audio processes were cleaned up. See [repair evidence (reference)](HISTORICAL-REFERENCES.md#ref-9000b07fdb4c). This does not certify every campaign string, embedded background numeral or Windows rendering.

The corrected runtime pack is installed under assets/fonts and is loaded at the next game start. The executable, ordinary INI and saves were not changed. The previous runtime pack is preserved in local/menu-font-fixes-20261104/baseline; copying it back and restarting rolls back this repair.


## Uniform strokes and shared texture cells — 2026-11-04, fourth pass

Interface v4 supersedes the third-pass sizing and vertical placement. The user still saw mixed stroke thickness, gaps, stray punctuation and a raised lowercase d. The third pass preserved font advances, but still scaled each glyph sideways by a different ratio. This changed the actual stroke width. The v4 source builder fits the centreline geometry into the available width first, then applies a common stroke. Both standalone font outlines and native lettering therefore use the corrected shapes. The native atlas uses one fixed horizontal scale per face; it does not stretch each glyph's finished ink. native-metrics.json in the editable pack records the space available in the original character cells.

The original game draws capitals and numerals one source pixel lower than lowercase letters. The native condensed face now uses 11.5 source pixels of cap height, with atlas top positions 0.25 for capitals/numerals and 1.25 for lowercase. After the original draw offset, their common baseline is 12.75. Descenders retain their additional depth. The special d cell is only 13 pixels tall, so it must share the lowercase placement rather than a separate short-cell placement. Transparent margins prevent texture filtering from sampling the next row's lettering. Tests measure final raster baselines, including d, and check both vertical cell edges; checking outline bounds alone had missed these problems.

Briefing punctuation shares original texture regions: the period is also the lower dot of percent, and comma/apostrophe reuse one mark with different source and destination origins. The previous per-character placement drew duplicates and applied some vertical offsets twice. The corrected source builder exports native-briefing-punctuation.svg and derives standalone punctuation outlines from the same geometry. The atlas consumes that shared artwork once. Two previously absent standalone marks bring the source package to 497 glyphs across nine faces. Original source extracts remain preserved.

Mission digits also have variable cell widths and positions, rather than the uniform grid previously assumed. The builder now follows both original numeral paths at 425B0C–425C7A: digit 1 uses x=0,width=10; digit 2 starts at x=11; digit 3 at x=25; digit 4 at x=40. The remaining rows and 0 follow the verified table in build_menu_fonts.py. This removes the slices through mission numbers without modifying their destination layout.

An independent subagent reviewed the implementation and images, verified the original glyph destination offsets and both numeral tables, and identified the remaining d placement and neighbouring-row filtering issue before final validation. The final metric checks cover equal stems in eleven representative glyphs, shared rendered baselines in 57 non-descending letters/numerals, transparent character boundaries, punctuation reuse and V/W separation. Validation results and exact display coverage are recorded in [fourth-pass evidence (reference)](HISTORICAL-REFERENCES.md#ref-268db6f0c53b). Earlier screenshots and test outcomes remain historical; no test implies complete campaign or Windows coverage.

The v4 editable and TTF archives are stored under assets/fonts and beside the original exports in the user's Documents output folder. The earlier archives remain available. The previous runtime pack is retained in local/menu-font-consistency-20261104/baseline. Restart after installing or restoring a pack; the game reads it at startup. No new setting or executable change is needed.

Fourth-pass display validation used Control Setup, settled mission 2 briefing and quit confirmation at 1024×768/60 Hz (4:3), 1920×1080/60 Hz (16:9), 3200×2000/120 Hz (16:10), and 3440×1440/144 Hz (ultrawide). These were private compositor modes on the current host, not four physical panels. The same font pack was used throughout. Baselines and proportions remained consistent; the smallest mode naturally resolves less CRT detail. All owned game and audio processes were cleaned up.

## Selective interface bloom — 2026-11-06

The 99 exact font/control texture matches now also register a reduced interface-emission gain. Source artwork, layout, shadows and text advances remain unchanged; the halo is a separate GPU pass. Native debug-menu text has its own explicit material tag. See [selective UI bloom](SELECTIVE-BLOOM.md#hud-and-menu-selection--2026-11-06).

## Graphics page reuse — 2026-11-07

The expanded graphics page now uses the accepted v4 native interface glyphs,
rather than rasterizing the standalone TTF with different proportions. The
repacking method and file format are documented in the [font asset guide](../assets/fonts/README.md).
The same face is used for labels, centred values, buttons and larger section
headings, even when Original presentation is selected. Existing font archives
and the 99-record runtime pack remain unchanged. See the [menu refinement
record](GRAPHICS-MENU-REFINEMENT-20261107.md) for this build's validation.
