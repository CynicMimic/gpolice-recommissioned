# Native presentation restoration

The modules in `src/render/` submit original engine geometry and source images
to the native renderer. They do not read legacy draw packets, use graphics
wrappers or copy a rendered world. A separate native CRT compositor now treats
frontend images after their ordinary drawing; gameplay bypasses it. The original software
frontend remains available through the reference backend. Native OpenGL is now
the ordinary launcher selection; the component evidence below retains the scope
of its original integration checks. See [NATIVE-BASELINE.md](NATIVE-BASELINE.md).

## Preserved menu artwork and pulse

The [CRT presentation](CRT-PRESENTATION.md) now places this high-resolution
frontend inside the supplied monitor and maps pointer coordinates through its
curvature. With `[CRT] Enabled=false`, the unprocessed centred 4:3 layout
described below is restored. Source art, logical controls and pulse are shared
between both presentations. The loading section's original image lifetime is
unchanged; the CRT view stays enlarged only when loading follows a movie.

`assets/menus/` contains five supplied menu backgrounds, one loading-artwork
master and five separate C056 development layers. The loading logo and label
also have separate, non-destructive crop layers under `layers/loading/`. All supplied PNGs are preserved byte for byte. The
2026-11-02 loadout addition maps `weapon-loadout-composite-1448x1086.png` to
original resource 1464 (`IMG pcwr`). The other mappings remain 1422 (general),
1434 (debriefing), 1454 (briefing) and 6935 (title). Only disc insertion 1430
still uses its original background. No separate loadout layer files were
supplied; the new composite is retained without inventing or flattening layers.

The current six-image `GPoliceMenus.bin` SHA-256 is
`12e0789f05e0f05a03eeb84a77f3382de9ba6cd6e4608db9c21d5dccb658df81`.
The five-image pack hash
`2fc6cfecab166cf742035555fdd27737bf0fd74653da90515c8691ad788896dc`
is the historical loadout checkpoint; its records remain byte-identical.
The preceding four-image pack hash,
`221b6e953f9a6978f12c7325e2d95e59fa0c4a836461e49ee40093d0eee514d3`,
is historical. Its four records and their pixel bytes remain identical in the
new pack; the loadout and loading records are appended. The reader accepts four-, five- and six-image packs. Older packs fall back to
original artwork for their missing loadout/loading entries.

`frontend_art.c` validates the complete pack, sizes, IDs, payload CRCs and EOF
before accepting it. It retains source-sized RGBA masters and uploads one native
texture per master. It contains each image within logical640×480, preserving the
slightly different general-screen aspect. Physical centring and a4:3 frontend
viewport belong to the native renderer. The art uses the configured native
texture filter; it does not create an intermediate640×480 image or16-bit surface.
The original menu update/draw stream continues, including highlight pulse.

`frontend_background.c` reconstructs the original100-entry image family:

| Original entry | Native behavior | Stack cleanup including return |
| --- | --- | --- |
| `4A62E0` | Clear image owner | 4 |
| `4A6338` | Register canonical resource handle, width, height | 4 |
| `4A63AC` | Remove image and its owned mutable source, if any | 4 |
| `4A6434` | Prepare marked images | 4 |
| `4A64CC` | Allocate original mutable source through its allocator | 4 |
| `4A6558` | Prepare one image | 4 |
| `4A6614` | Upload original source pointer into a native texture | 4 |
| `4A6900` | Draw source rectangle at original destination | 20 |
| `4A7168` | Original same-position rectangle convenience entry | 8 |

Original menu source pixels are **BGR555**: high five bits blue, middle five
green, low five red. The native decoder was corrected on 2026-11-07 after
Original mode exposed red backgrounds. Earlier wording here misread the source
register flow. At 4A6846 the low bits remain in EBX, which shifts through the
red-mask offset at stack+84 (derived from 579748); the high bits enter EDX and
shift through stack+78 (blue mask 579750). ESI carries green through stack+90.
The destination mask names alone do not establish source order. Direct native
asset decoding expands each five-bit component to eight bits and ignores the
unused top bit. `tests/frontend_image_original.py` executes the original loop
for all 65,536 input words and compares native decoding against its output.
See [menu refinement evidence](GRAPHICS-MENU-REFINEMENT-20261107.md).
Canonical sources are pinned through `gp_engine_resources` only while
uploading; the leases are released before resource-owner resets. Original mutable
image memory continues through original allocation4AA0D7 and free4BE0EA. The
module never constructs DirectDraw/Direct3D objects, and image records' legacy
object fields remain zero. Master selection uses the original raw resource CRC,
before colour expansion; unmapped IDs draw their original source textures.

Main integration calls `gp_frontend_images_configure` before rendering,
`gp_frontend_images_attach` after native session attachment, and
`gp_frontend_images_detach` before native session/context destruction. The image
module does not retain the session resource owner's callbacks between calls.
The native-render integrator owns the nine entry wrappers. Resource entries may
run outside a frame; draws require an owned native frame. Original draw flag1,
when57969C is nonzero and57962C has bit2, selects a full640×480 background. The
original hardware branch copies six rectangles from52577C and draws their union
at0,0, ignoring the caller's rectangle. The native path draws the same complete
source with one quad; it does not recreate the old256-pixel texture limitation.
Without both original conditions, the flag is ignored and the caller's rectangle
is retained. Additional frontend frame-boundary work requires observed runtime
evidence; image draws never create a hidden frame of their own.

## Loadout replacement — 2026-11-02

The supplied 1448×1086 composite is a 4:3 image. The background owner identifies
original resource 1464 by the CRC32 `a5731774` of its 614,400-byte BGR555 payload.
That identity was recovered from the port's own `RES.RDI`/`RES.RDT` archives,
not inferred from a filename. Its SHA-256 is recorded in the asset manifest and
[evidence record (reference)](HISTORICAL-REFERENCES.md#ref-90ff97a45933). Only a full frontend
background draw selects the replacement; arbitrary cropped images and gameplay
textures keep their original paths.

`gp_frontend_art_load` validates the pack before accepting any image, converts
BGRA channel order to RGBA without resampling, and retains the source pixels.
On first use, `gp_frontend_art_draw` uploads that master to a native texture.
Subsequent frames reuse the texture. The native renderer fits its logical 4:3
menu canvas within the current output resolution. There is no intermediate
640×480 artwork raster and no modification to the user's game resolution.

Only the background changes. Original mission/wingman information, weapon name,
supply, description, Continue/Abort controls and hit-testing remain in charge.
The weapon preview still uses [elapsed-time rotation](LOADOUT-SPIN.md), and the
original highlight pulse is preserved. The [frontend cache](NATIVE-FRONTEND-CACHE.md)
still redraws changed commands and keeps frontend anti-aliasing disabled even
when gameplay requests MSAA. No input, AA or gameplay setting was changed.

Rebuild the pack with `python3 scripts/build_menu_pack.py --output <new-file>`.
The builder checks the preserved PNG hashes and dimensions and writes their
lossless BGRA pixels in the manifest's explicit `pack_order`. It refuses to
replace an existing output. Compare the result with the canonical pack before
installing it; the recorded rebuild was byte-identical. `Frontend.Enabled=false`
continues to select original artwork. A missing/corrupt pack while enabled is a
startup configuration error rather than a silently partial replacement.

The private native test used the exact installed binary
`2ef6691b609e8ad96f9d3d469fb6dd528f4bbb4399cec2aef01145e21fa83995`,
3200×2000 output, copied Mission 2 saves and an isolated silent audio sink. The
loadout screenshot shows the supplied artwork with correctly positioned text
and cannon preview. Down changes to an IR missile, including its model, name,
supply and description; Up returns to the cannon. Captures are under
`local/loadout-art-20261102/run/`. Renderer diagnostics report frontend
640×480 logical layout, 3200×2000 physical output and zero AA samples.

Five focused CTests passed: masters, preserved pixels, original image owner,
loadout rotation and frontend caching. The extended master test also checks old
four-image packs, unknown counts and corruption in the fifth image. ASan/UBSan
passed with leak detection disabled because the sandbox's ptrace environment
prevents LeakSanitizer from running. This is not a leak-check pass. The private
probe terminated its owned processes after capture and verified native/audio
cleanup; it did not test normal in-game exit. Other missions, every weapon and
Windows were not newly verified.

The installed binary was built from the current working tree, including the
pre-existing default-off smoke experiment; this change does not enable or edit
that experiment. Existing unrelated work is preserved. Normal settings, saves,
all four prior masters and all five prior layers were hash-checked unchanged.
To roll back, restore `build/gpolice-native` and `assets/menus/GPoliceMenus.bin`
together from `local/loadout-art-20261102/baseline/`. Keep later user configuration
and save edits. The retired Wine/DLL installation is not a deployment target.

## HUD text and map presentation

With the reviewed [phosphor HUD pack](HUD-PHOSPHOR.md) loaded, the original text code now selects reconstructed Maz atlases and the older angular vector override is bypassed. `VectorText` remains stored and becomes effective again when the pack is disabled. The following describes that fallback path; map scaling and the outer FPS counter remain unchanged.

`hud_text.c` ports C033/C035 angular vector lettering at original44C184. It uses
the original string, position, font scale, colours, effects mask and flight/HUD
state. Opaque text submits native lines; translucent text submits disjoint
coverage rectangles, so crossing strokes blend once. The complete string is
validated before any geometry is emitted. Fixed-size caches avoid per-frame
allocation. Unsupported dimensions, strings or scales return to original bitmap
text. `[HUD]VectorText=false` selects that authentic path. TextStrokePercent is
50..300; the chosen default is150.

`map_text.c` ports C037's destination-only map scaling. It preserves the original
case-sensitive atlas, glyph widths, original atlas coordinates and font selector,
while scaling destinations and advances by the same factor. Width calculation,
header/footer placement, whole-glyph clipping and thirty map icon/layout operand
sites are included. It never modifies the original atlas or shared clip bounds.
`[HUD]ScaleMap=false` preserves original behavior. The factor is calculated from
the current game dimensions at use, so the old one-time459D60 initialization
patch is unnecessary. Three original pause-label/centering corrections are also
source-level changes in the presentation integrator.

`bitmap_text.c` also exposes the authentic original HUD font to native host
strings, including the FPS overlay when vector lettering is disabled or its
resolution conditions are not met. It reads the original glyph-origin table at
509AB0 and selects the original6×6 atlas514D98 for scale1 or12×12 atlas514DF4 for
larger scales. It retains original uppercase handling, unsupported-character
spacing,6×scale destination cells and RGBA, submitting those original images
through the existing native sprite owner. It does not synthesize a guest string,
borrow an emulated stack, or allocate replacement font textures. Coordinates are
logical engine pixels; the caller chooses layout and opaque/translucent colour.
Add `bitmap_text.c` to the native-render target for `gp_bitmap_text_draw`.

Main reads `[HUD]VectorText`, `[HUD]TextStrokePercent`, `[HUD]ScaleMap` and calls
`gp_hud_text_configure` and `gp_map_text_configure`. Add `hud_text.c` and
`map_text.c` to native-render and run `scripts/integrate_presentation.py` after
lifting. The script validates every expected duplicate count before writing and
is idempotent. Entry wrappers adjust only the original return/stack contract;
native helpers do not change aircraft, mission or camera state.

## Evidence and limits

- `tests/frontend_assets.py`: ten supplied PNG hashes and pack hash, five
  payload CRCs, and decoded PNG pixels exactly match pack bytes when Pillow is
  available. It was available for the recorded check.
- `tests/frontend_art.c`: five master dimensions, aspect containment, native
  texture caching, GPU release/reupload, original-only fallback, and corrupt,
  truncated or trailing-data pack rejection; sanitizer pass.
- `tests/frontend_background.c`: every16-bit BGR555 input, canonical lease
  balance,100-entry capacity, prepare/draw/crop/update/remove/clear, full-background
  flag conditions, and mutable allocation cleanup; ASan/UBSan pass.
- `tests/frontend_image_original.py`: hash-pinned original prepared geometry and
  original six-rectangle table,64 different caller rectangles, exact640×480
  coverage without overlap or gaps, original saved registers and stack cleanup.
- `tests/hud_coverage.c`:368,970 glyph/scale/weight cases, exact union with no
  overlap, gaps, overflow or out-of-cell coordinates. Maximum351 rectangles is
  below the fixed512 capacity.
- `tests/hud_map_text.c`: native HUD geometry/colour/alpha, fallback boundaries,
  map atlas/case/width/UV/scale/clipping/header/footer; ASan/UBSan pass.
- `tests/bitmap_text_original.py`:16,384 cases execute the hash-pinned original
  44C184 routine and compare its emitted glyph requests to the native host
  helper for all256 byte values, scales1..32 and both opacity choices. It checks
  source atlases, origins, spacing, colour, original ABI and invalid-input
  rejection before drawing; normal and ASan/UBSan passes.
- `tests/presentation_integration.py`: fixture and actual disposable lifted
  sources, idempotence, refusal without writes on seam drift, and C syntax.
- Six original line preparations are independently checked against the original
  lifted implementations by `tests/native_render_line_original.py`:24,576 cases,
  including the two direct RGB entries in `engine_lines.c`.

The component checks in this historical list establish source/data contracts.
The dated loadout runtime validation above supersedes its menu-only limitation.
Those original checks alone do not establish live native
GPU menu, font, mission, visual or performance acceptance. In particular, the
image frame order remains an explicit integration limit.
Root-owned runtime evidence and renderer documentation record later verification.
Windows work remains documentation-only: the owner/callback interfaces and C
decoders are platform independent, while the SDL/GL context and deployment path
need a separate future Windows adapter and validation.


## Loading-artwork export — 2026-11-02

The original loading artwork is separate from the full-screen IMG menu masters.
TEX resources 2037, 2040, 2043 and 2046 (`loading1` through `loading4`) are four
128×128 indexed textures. Three join horizontally to form the metallic GP logo;
the fourth contains LOADING. The native texture decoder's RGB6 palette expansion
and keyed transparency were retained exactly. Two archive-group copies decode
to identical pixels. This paragraph records the original export. The subsequent runtime replacement
is described below.

The export is preserved under `local/exports/loading-screen-20261102/`, including
all four tiles, a transparent logo strip, separate label, manifest and README.
The 384×160 combined image is an editing preview with the label below the logo;
its arrangement is not a measured full-viewport screenshot. Exact in-game
placement and scaling were not verified. Original tiles remain unscaled and
pixel-checked. The export is also copied to the user's menu Downloads folder.
No native binary, settings, saves, pack or original archive was changed, and no
gameplay launch was required. See the export README for decoding and provenance.

## Loading replacement and frame lifetime — 2026-11-03

The supplied first-pass `ChatGPT Image 3 Nov 2026, 11_36_19.png` replaces the
loading emblem and label in the native Linux port. Its exact 1536×1024 RGBA bytes
are preserved as `assets/menus/replacements/loading-artwork-1536x1024.png`, SHA-256
`3b28cefb471a37295148c7080949cb520536045381441a3d172170478e8deede`.
No new image generation, font replacement, sharpening or raster upscaling is
performed. The pack retains the complete source and its alpha; the GPU samples
separate source rectangles for the logo and LOADING text. Black outside the
artwork comes from the loading frame's clear, not a newly painted background.

The original OEM routine `458EA4` establishes a 640×480 reference layout. The
three logo tiles start at (155,120), (283,120), (411,120), and the label tile
starts at (278,280). Each asks `46C158` / `49D0B4` for source (0,1,127,127)
scaled to 128×128. Original decoded opaque bounds are (31,4)..(300,128) for the
joined emblem and (1,2)..(87,26) for the label. These source facts establish the
visible destination boxes, including the gap below the emblem. The earlier
384×160 export preview deliberately did not establish these in-game positions.

The new logo crop is x=114, y=85, width=1279, height=675; the label crop is
x=495, y=768, width=556, height=159. Both include a small edge margin. Each fits
inside its original visible box with a single scale and is centred within it.
The supplied emblem is proportionally taller than the original, so it occupies
less width at the original height; it is never stretched to force the old shape.
`frontend_art.c` converts reference coordinates through the actual pixel viewport
and current logical dimensions. This handles loading frames that already have
game-sized logical dimensions while preserving centred 4:3 presentation at the
selected output resolution. There is no intermediate low-resolution raster.
The separate SVG crop layers and `layout.json` reference the unchanged PNG;
they remain independently editable without resampling or flattening the source.

The original draws the logo only during its initial -1 progress calls. Its
later progress draws assumed retained framebuffer content. The native renderer
clears each complete frame, and the baseline private capture shows a bare
progress bar after that initial draw. `integrate_presentation.py` now brackets
`458EA4` and both copies of its return with an explicit loading scope. Scope is
cleared on routine return and frontend-owner detach. `native_session.c` chooses
the frontend phase while that scope has a replacement master, retaining zero
menu MSAA and normal frame caching. `main.c`'s existing end-of-frame overlay draws
the two replacement regions on every submitted loading frame. Progress geometry
and original update/timing remain untouched. The scoped drawing cannot persist
into flight or a normal menu frame. Identical frames remain eligible for reuse;
changing progress continues to redraw normally.

The original four scaled tile calls still perform their resource and material
transitions. Only the exact 128×128, keyed, unrotated full-tile requests for owner
cells `51D2C4`, `51D2D0`, `51D2DC`, `51D2E8` are suppressed when replacement
art is active. Other sprites retain their existing path. This is an OEM-specific
source integration, not a general filename-based texture substitution. The sixth
pack record has ID 2037 and a checked 1536×1024 size; the other five records stay
unchanged. Missing/corrupt enabled packs fail startup; a valid old four/five-image
pack or `Frontend.Enabled=false` keeps the original loading path. Disabling art
also retains the original native progress-only-frame limitation.

The installed executable is byte-identical to the tested candidate. Nine focused
CTests passed, along with address/undefined-behavior checks for the art and
frontend-owner modules (leak detection disabled). A lossless pack rebuild is
byte-identical, all five earlier records remain unchanged, and normal settings
and save hashes still match the pre-change checkpoint. Private 3200×2000 runtime
captures at 10.3 and 11 seconds show the same artwork while the progress bar
advances. A same-build run reached visible city gameplay without retaining the
loading image. Owned native/compositor/audio processes cleaned up. These are
offscreen runtime checks, not a user-visible desktop acceptance test.

Build and asset details, capture identities and validation limits are recorded
in [the loading evidence (reference)](HISTORICAL-REFERENCES.md#ref-6bd3b49e448c). Rollback files
are under `local/loading-art-20261103/baseline/`; restore its native executable
and five-image pack together, preserving later settings/saves. For a source
rollback also restore the changed presentation owner, scaled-entry adapter,
main/session changes and presentation integrator, then regenerate and rebuild.
The baseline contains the pre-existing unrelated work; do not use repository
HEAD as a blanket rollback. Windows and full-campaign coverage remain unverified.
