# Graphics menu implementation — 7 November 2026

This is the initial implementation checkpoint. [Later menu refinements](GRAPHICS-MENU-REFINEMENT-20261107.md)
supersede its layout, pointer, arrow wrapping and save-acknowledgement behaviour,
and correct Original background colours. Historical build identities and results below remain unchanged.

The approved graphics design is implemented as a wider, taller scrolling native
page. The final user adjustments replace the proposed V-Sync modes with Off / On,
remove Racc from the game and settings, and add Display FPS at the end of More.
The installed profile is Medium with 90° FOV on a 4:3 horizontal baseline.
[The current guide](GRAPHICS-MENU.md) describes controls, presets, application
boundaries, INI ownership, filtering, failure handling and recovery.

## What changed and why

The original page exposed nine legacy settings and reported native AA/filtering
as unavailable. A native page now owns twenty controls while retaining the OEM
entry, background ownership and return-to-options cleanup. Fixed title, preset,
help and buttons surround eight visible rows; inline section labels and a
proportional scrollbar make the Display/Advanced/More groups accessible.
Accepted source font designs are rendered directly from their archived TTFs.

Schema 2 gives each menu choice one semantic value. The parser derives renderer
fields, removing combinations such as nearest filtering plus a misleading AF
selection. Presets own quality/style settings; resolution, FOV, V-Sync, gamma,
bloom strength, shadow opacity and Display FPS remain personal preferences.
Original changes HUD/menus to Original; other tiers restore HD/Recommissioned.
Gamma, traffic and animated textures are applied at the next mission load.

Renderer and resource changes run after a completed frame. The backend verifies
exact AA allocations, updates existing texture samplers, and retains reusable
SMAA resources. HUD/menu changes select and validate assets, then refresh GPU
resources while preserving original registration ownership. No process restart
is needed for these controls. Resolution changes use a 15-second Keep/Revert
transaction. The INI is replaced atomically only after successful application
and confirmation; Cancel leaves its bytes unchanged.

The Racc replacement's code, embedded portrait, rotation selector, generator
and INI schema entry were removed. Original indexed billboard data is retained
only as a test fixture and renders without a replacement image. The supplied
portrait is preserved outside game assets in the recovery snapshot. An imported
historical INI must have its obsolete `[Billboards]` section removed.

Display FPS uses the existing `Overlay.ShowFPS` preference. It is not drawn in
menus, movies, loading or pause. Gameplay uses fixed 24-pixel cells and an
8-pixel inset, regardless of resolution or HUD style. This replaces the former
width-dependent size and removes the menu screen-label submission. See
[the FPS guide](NATIVE-FPS.md) for timing ownership and physical-pixel semantics.

## Validation and evidence

Installed executable SHA-256: `d9754df7bb94ef8932d9cd38aae24169adb5ad2304978c3e45c4e17f408c6dc7`.
Installed Medium INI SHA-256: `c72c37aed309e0167c42b874c452dac0418245819165bc1b7752cc8004329093`.

The [More page capture (reference)](HISTORICAL-REFERENCES.md#ref-c13fcd418fb5)
shows the final Display FPS control; the [gameplay capture (reference)](HISTORICAL-REFERENCES.md#ref-610611c0fe68)
shows its reduced size.

Machine-readable identities and final results are in
[graphics-menu-20261107.json (reference)](HISTORICAL-REFERENCES.md#ref-b686066f5a6b). Raw logs,
captures, private profiles, input scripts and cleanup records are retained under
`local/graphics-menu-20261107/`. Runtime probes use copied saves, an owned
headless display, native SDL X11 and isolated hardware-free silent audio.

- The final regression suite passes **122/122** tests. It includes guarded menu
  source integration, first-run creation, migration, conflict rejection,
  dependencies, FOV projection and preset preservation.
- All **25 preset-to-preset save transitions** pass. Saving compares parsed
  string values and preserves unrelated file content.
- The GPU renderer fixture passes **48 AA/filter transitions**, covering two
  rounds of four AA choices by six filtering choices, with exact 2× and 4× MSAA
  accepted by the local driver. Frontend/game phase transitions and sampler
  state are checked, and an invalid sample request is rejected.
- FPS CPU checks cover eight drawable resolutions, each with two logical-size
  mappings. GPU pixel checks pass at 640×480, 1600×1000 and 3200×2000, plus 2×
  and 4× MSAA at 1600×1000. They verify fixed size, pixel bounds and zero menu,
  hidden-HUD and disabled-counter pixels.
- Original billboard regression checks cover five original slots against five
  palettes, with byte-exact uploaded pixels, no extra image, cache refresh and
  balanced resource release.
- All five presets load Mission 4 at 1600×1000 with a 90° reference FOV,
  producing a focal length of 667. These runs precede the final pointer-only
  repair; their exact executable hashes are retained separately.
- Live Medium → Original → Medium saves succeed without restarting. The same
  process then enters Mission 4 with V-Sync On and Display FPS Off. A separate
  Keep transaction saves the selected 640×480 mode. These also precede the
  final pointer-only repair; rendering and persistence code is unchanged.
- On the installed executable, the pointer/flight probe checks a mouse FOV
  adjustment, persistent scrollbar movement, Cancel, return to gameplay,
  relative steering and pause/resume. Final captures and cleanup are recorded
  in the evidence file. The final 122-test suite was repeated after this repair.

The earlier display-timeout probe changed 1600×1000 Desktop to 640×480, presented
the confirmation screen, then restored Desktop after 15 seconds without writing
the INI. This probe predates the final Racc/FPS presentation adjustments; the
resolution transaction itself is unchanged. Historical and final probe binary
hashes remain separate in their result files.

## Problems found during implementation

The first settings-application hook ran from the host presentation pump. That
pump can execute while the engine still owns a frame, so the renderer correctly
rejected resource changes. Application now runs from an explicit engine
completed-frame callback, after frame ownership has been released.

A second live test exposed an INI verification mismatch when changing Original
back to Medium. The comparison included unused bytes beyond string terminators.
The save owner now compares each parsed value as a string; the regression writes
and rereads every preset transition. Failed saves retained the original INI and
restored runtime settings. The rejected-run evidence is preserved under
`style-switch/` and `restore-medium/`; those runs are not counted as passes.

The initial mouse probe exposed the OEM relative-mouse capture still active
inside the native page. The menu now scopes a visible absolute pointer through
the input owner and restores the prior capture policy on exit. Scrolling no
longer snaps back to an offscreen keyboard selection on the next idle tick.
The rejected `final-mouse/` run is retained; pointer repair is validated separately.

The ordinary sandbox could not bind the private audio socket. Authorized private
runtime checks used the host-side test harness with the same isolated silent
sink, copied-save and owned-cleanup boundaries. Software Mesa also substitutes
four samples for two on this system, so exact-MSAA verification used the local
hardware driver rather than treating that substitution as a supported mode.

## Limits and recovery

These are focused native Linux checks, not full-campaign or performance
acceptance. Physical controller operation, focus-loss display recovery, every
monitor/compositor, scanout timing, latency and Windows remain unverified.
Offscreen FPS values are not controlled performance comparisons. No triple
buffering is implemented or exposed; V-Sync On requests ordinary synchronised
swaps. The source/runtime checks do not claim exhaustive combinations of all
sliders, missions and hardware.

The pre-task snapshot contains 621 files with SHA-256 identities under
`local/graphics-menu-20261107/baseline/`. It includes the prior executable, INI,
CFG and affected source/documentation, and has an additional recovery copy of
removed portrait source assets. The working tree already contained unrelated
work. Roll back only menu/FPS/removal-owned changes and restore the prior binary
with its matching schema-1 INI; do not broadly reset the checkout or saves.
