# Graphics menu layout, lettering and input refinement — 2026-11-07

The later [graphics follow-up](GRAPHICS-FIXES-20261107.md) supersedes this
checkpoint's blue panel, arrow-only sliders and absolute-pointer input.

This update follows the expanded Graphics Setup implementation. The user asked
for the original background title, target cursor and recreated interface font,
a narrower transparent panel, centred setting values, and predictable pointer
controls. The [current guide](GRAPHICS-MENU.md) describes the resulting interface.
Earlier measurements remain in the [initial implementation record](GRAPHICS-MENU-20261107.md).

## Layout and lettering

The panel occupies (88,100) to (552,464) on the 640×480 logical canvas, matching
the approximate sides marked in the user's image. It retains the same vertical
space and scrollable nine-row viewport. The original Graphics Setup title stays
above the panel. Duplicate branding, the extra heading and blue rule, option
explanations and the footer control legend have been removed. Panel opacity is
168/255, about 66%, so the original artwork is more visible.

Labels align at x=100. Arrow centres are x=312.5 and x=512.5; each option value
is centred at their midpoint, x=412.5. Numeric sliders and their value form one
centred group. Display, Advanced and More use the same face at a larger size,
centred across the panel with 32 logical pixels allocated between groups.
The scroll track remains independent of the fixed Preset and Cancel/OK rows.

The direct standalone TTF rendering had different proportions from the earlier
native graphics menu. `scripts/build_graphics_font.py` now repacks 69 exact
accepted v4 glyph images from `GPoliceMenuFonts.bin`, using original character
rectangles, width-plus-one advances, five-pixel spaces and the one-pixel capital
and numeral destination offset from original routine 43AC44. It does not change
the accepted source pack. Extra punctuation needed by the expanded settings is
rendered from the same archived Interface Condensed outlines and common scale.
The resulting alpha atlas is validated and uploaded once, then shared by labels,
values, buttons and headings. See the [font asset guide](../assets/fonts/README.md)
for format, hashes and rebuild dependencies. Original presentation still uses
this recreated face for the expanded page's controls.

## Pointer and save behaviour

The page draws the original 32×32 target resource at the same hotspot used by
42CFB8. Pointer mapping passes through the renderer's viewport and inverse CRT
mapping, so drawing and hit tests agree. While the native page owns that cursor,
the engine bridge suppresses its old direct-quad submission; otherwise a faded
second cursor remains behind the translucent panel. Closing restores the normal
cursor ownership and updates the original cursor position.

Mouse movement highlights the row or button under the cursor. Clicking text,
a value or a slider track selects that row but does not modify it. Only the
arrow hit areas change values. Settings and resolutions stop at each end;
unavailable arrows are grey and do nothing. Dependency-disabled rows disable
both arrows. Keyboard/controller navigation preserves its own focus highlight
until pointer movement takes over. Scrolling does not get undone by automatic
keyboard focus tracking.

One click on Cancel discards the candidate. One click on OK applies and persists
it; successful saving schedules closure on the next original input tick. This
uses the same original page-return path as Cancel, avoiding both an extra saved
acknowledgement and the briefly empty parent page seen when closure happened
inside the completed-frame callback. Display changes retain the existing timed
Keep/Revert confirmation. Errors remain explicit temporary notices.

## Original background colour repair

The red tint was an incorrect source-channel interpretation. Original menu
pixels are BGR555: low five bits are red and high five bits are blue. The earlier
RGB555 description was wrong. The native decoder now follows the original
4A6823–4A68AE upload loop. Source media and HD artwork were not edited.

`tests/frontend_image_original.py` executes the hash-pinned original colour
conversion instructions for all 65,536 input words and compares expanded output
against the native decoder. It also retains 64 original geometry/clipping
cases. Both comparisons passed. This is stronger evidence than judging a blue
screenshot alone. The correction applies to the original frontend image path;
it does not change world texture decoding.

## Validation and limits

The final executable was built locally. All 123 regression tests passed on an
owned headless display, along with the GPU renderer update fixture's 48 AA and
filter transitions. The new menu input test drives the actual page code through
hover, every control's limits, disabled dependencies, text/track clicks, scrolling,
one-click save/cancel, entry release gating and display confirmation/focus loss.
The original background oracle passed all 65,536 colours and 64 geometry cases.

Private game runs use copied settings/saves and hardware-free silent audio.
The final 1600×1000 save run visibly verifies the centred narrow layout,
recreated lettering, one target cursor, hover highlight and one-click return to
Options; its private INI records the test's FOV change from 90 to 91. The user's
actual INI is preserved. A 640×480 run verified scrolling to More, hover and
one-click Cancel, with its private INI unchanged. A style-transition run saved
Original → Medium → Original and reopened each page without restarting. The
final Mission 4 run left the menu, entered flight, demonstrated mouse steering
(heading 0° → 4.50°, pitch 0° → 3.00°), paused and resumed with simulation time
advancing again. All four runs delivered their planned inputs, captured complete
frames and cleaned up their owned game/audio processes. Results and hashes are recorded in
[the evidence file (reference)](HISTORICAL-REFERENCES.md#ref-d56045226132).

The optional historical font-metrics script could not run in the available
Python environments because `fontTools` is absent. No font source was modified;
the existing pack regression, checksum verification, exact glyph-copy check and
visual runtime checks cover this reuse. This is bounded Linux/OpenGL evidence,
not acceptance of every physical display, controller, mission, GPU or Windows.

## Recovery

The pre-refinement executable and selected changed source/document files are
saved under `local/graphics-menu-refinement-20261107/baseline`, with their hashes
in `manifest.json`. This is a task-specific recovery set, not a complete checkout
snapshot. Restoring the old executable alone returns the earlier menu behaviour;
the newly added atlas is harmless to that executable. Do not restore the saved
INI over later user changes. Source recovery must be selective because the
checkout contains unrelated ongoing work. The original media, font archives,
ordinary INI/template and source saves remain preserved.
