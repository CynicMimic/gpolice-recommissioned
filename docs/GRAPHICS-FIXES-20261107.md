# Graphics Setup follow-up — 7 November 2026

The graphics panel now uses neutral black at alpha 128/255, about 50% opacity,
instead of blue at alpha 168/255. This visually matches the supplied original
Control Setup reference more closely; the screenshot does not establish an
exact original alpha value. The existing panel bounds, background title,
recreated font, blue hover highlight and centred values are retained.

## FOV and configuration

The accepted range is 70–90 horizontal degrees on a 4:3 baseline, with 80 as the
new template and parser default. The visible value is just the number (for
example, `80`). It remains Hor+: wider screens show more horizontally without
changing vertical framing. Presets continue to preserve FOV. The schema,
projection validation and menu limits share these bounds. `config.c` clamps old
91–100 values to 90 when reading an INI; new setter requests above 90 are
rejected. This narrow migration avoids making a formerly valid profile fail to
launch, without silently accepting arbitrary invalid input. The file changes
only when the user explicitly saves.

The live profile already used 80, so its FOV value needed no replacement. Its
range comment was updated. A later external edit changed the mouse wheel weapon
bindings from 9/10 to 0/0 during this task; that newer preference was preserved.
The Low quality profile and other current preferences were not replaced by the
Medium first-install defaults.

## Mouse ownership and dragging

The previous graphics menu released relative mouse capture and read absolute
SDL desktop coordinates. That introduced a different movement scale and desktop
acceleration policy. Graphics Setup now retains the original DirectInput capture
policy and reads the original cursor coordinates at 0x5052EC/0x5052F0, adding the
same 16-pixel target hotspot used by other menus. Original frontend input remains
the sole consumer of relative motion. Modal input cleanup discards buffered
events but preserves pending mouse axes until that poll. Dropping those axes
every menu tick initially froze the cursor during the private check; the final
implementation fixes that ordering issue. Drawing and hit testing share logical
coordinates, and the CRT presentation transforms them together.

Enabled FOV, bloom intensity and shadow opacity sliders accept a track click
and a held left-button drag. Their fixed 100-pixel track maps to the inclusive
integer range with rounding and endpoint clamping. A drag remains assigned to
its starting row when the pointer leaves that row; release or a focus/capture
boundary cancels it. Text and labels still only select. Disabled sliders ignore
track input. Arrows continue to move one step and become unavailable at limits.
Edits stay in the candidate configuration until OK; Cancel leaves the saved
profile unchanged.

## Haze investigation

No haze rendering change was made. Private Mission 4 comparisons at 80° show
Original using the authored coloured horizon and Atmospheric using the separate
height-based colour integration. Logs confirm density zero in Original/Off and
positive density in Atmospheric. All modes retain radial distance fading.
The user will retest the reported appearance. A new model regression exercises
Atmospheric → Original → Off repeatedly, checking that atmospheric density never
leaks into the other choices. This is bounded evidence, not a claim to have
reproduced or fixed the user's reported haze mismatch.

Early captures at 28–30 seconds showed the world black while the mission was
still transitioning. Longer runs captured the populated city and cockpit. The
same issue occurred at both 80° and 90° and with the diagnostic original haze
path; those early captures are not evidence of a FOV or haze regression.

## Validation and recovery

Final binary SHA-256: `9325c74524dd5790a1834d6d62c8a3ab458b78bb6d831d1257e89ab6b85cb0f8`.

The retained private menu sequence resets the cursor to its original bounds,
moves it by 320/189 counts, drags FOV from the left side through the upper range
and back to 81, then cancels. Observations show hotspot (336,205), then (386,205),
and (136,445) over Cancel. A final 30-count movement after leaving the page
checks the original Options cursor. Screenshots verify the neutral panel,
hover, number-only FOV and single-click return. Runtime tests use private X11
compositors, hardware-free silent audio, copied saves and owned cleanup.

The focused regressions cover all numeric slider endpoints, dragging beyond the
row, release/focus cancellation, disabled controls, FOV defaults/migration and
pending relative motion. The first added haze test reused deliberately invalid
range data from an earlier fixture; restoring a valid range corrected the test.
All 123 regression tests and the GPU graphics-setting transition check passed.
Final test outcomes and runtime identities are recorded in
[the evidence file (reference)](HISTORICAL-REFERENCES.md#ref-0a1e6182be1b).

Recovery copies of the pre-change sources, configuration and executable are
under `local/graphics-fixes-20261107/baseline/`, with a SHA-256 manifest. Restore
only the files needed for this change and rebuild; do not restore the whole
working tree or overwrite subsequent user settings. Other GPUs, Windows, every
mission, and the user's physical mouse feel remain outside this bounded check.
