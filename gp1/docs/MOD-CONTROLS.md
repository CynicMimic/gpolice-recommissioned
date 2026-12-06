# Imported mod controls

**Controls update, 8 November 2026.** The native game now uses [Mouse and keyboard and Gamepad setup](CONTROL-SETUP.md). Debug shortcuts start unassigned. Key names and menu instructions below describe the earlier bindings used for the recorded feature checks.

For the Xbox 360 pad and other mapped controllers, use the [gunship controller layout](NATIVE-CONTROLLER.md). Both flight profiles can be used alongside the keyboard and mouse described here.

The native import preserves the former mod's saved flight controls, inspected
on 2026-11-01. This page explains that import and its historical validation;
the current native debug tools are linked below. This is a separate native
implementation; it does not load the
mod DLL or change the original mod installation.

| Control | Action |
| --- | --- |
| Mouse | Look/aim, sensitivity 100/100, normal vertical direction |
| W / S | Increase / decrease thrust |
| A / D | Turn left / right |
| Q / E | Strafe left / right |
| Space / Left Ctrl | Hover up / down |
| Left Shift | Airbrake |
| Left mouse / F | Fire; also skip supported scripted scenes |
| Right mouse | Scan; tap once and keep the target centered |
| Wheel up / down | Next / previous weapon, paced at 180 ms |
| V | Next weapon |
| C | Change view |
| Up / Down arrows | Pitch up / down |
| Escape | Pause / resume |

The import is applied once to each native save folder. Its marker and backup
are `.native-controls-import.json` and `.native-controls-before.cfg`. Subsequent
native Control Setup edits survive launches. Existing graphics, audio and save
files are preserved. The profile is `config/mod-controls.json`; the import
command can read a later mod installation explicitly. It never writes there.
For a fresh overlay, `config/native-default.cfg` supplies the previously verified
native software settings; only the keyboard/controller fields are replaced.

The native keyboard serializer now recognizes `KEY_NONE`. Using the original
`UNAVAILABLE` fallback would cause the game to replace the complete layout.
Mouse flight reads the existing DirectInput poll without consuming movement a
second time. Sensitivity carries fractional counts; heading wraps freely and
pitch clamps at the mod's +/-16000 angle units. Pause, focus, special scenes,
held menu clicks, keyboard steering precedence, and wheel burst handling follow
the established mod policy. Current gunship strafing reproduces the PAL Weapons
of Justice slide response and applies its bank to the actual ship transform.
The original PC velocity setter, collision handling and alternate vehicle remain
active. [Gunship slide behavior, evidence and rollback](WOJ-STRAFE.md)

Native free camera, HUD and numeric-keypad FOV tools are now integrated.
The current debug keys are F2 for free camera, F3 for the HUD including FPS, and
F4 for all vehicle shadows. These do not overwrite the imported flight bindings;
custom in-game bindings still need a collision check. See
[CAMERA-TOOLS.md](CAMERA-TOOLS.md), [KEYBOARD-CONFIG.md](KEYBOARD-CONFIG.md) and
[SHADOWS.md](SHADOWS.md). Full campaign progression and subjective control feel
retain their user acceptance boundary.

Implementation provenance: read-only C026/C053/C054/C055 mod sources in
`mod/src/input/{mouse.c,mouse-relative.h,mouse-wheel.h}` and
`mod/src/strafe/`. Saved CFG SHA-256:
`b5b4a948219e6dc4891cc4932f733080b3a89be4f31ff8ff886765fbeb3ce62c`;
saved INI SHA-256:
`cb18d7b464f06949904d3db8511dbd9c0cdc4831d265d0253d7f71e1ddd0bbd5`.
The historical controls import used 127 generated hook copies. The current PAL
slide shares the OEM hash guard and has an updated alias inventory in
[evidence/controls-integration.json (reference)](HISTORICAL-REFERENCES.md#ref-67190a5f65c2). `scripts/lift.sh` reapplies the integration after a fresh translation.

Historical import validation: seventeen native/component tests, four import/integration tests,
nine private-input confinement cases and 3,744 original speed comparisons pass.
Private X11 and native Wayland flights verify relative mouse aim, Q/E and
pause/resume. X11 additionally verifies full 360-degree mouse turns, both pitch
limits/reversal and held-Q pause suppression. The original pause list reads the flight pitch bindings in reverse. Its four
key-query sites now use physical arrows while paused, retaining the original
key-edge handling without changing flight bindings. Runtime checks verify both
arrows, Quit confirmation and return to the campaign menu.
See evidence/mod-controls.json and evidence/controls-strafe-review.json for
bounded results and exact build identities. Later desktop Mission 1 acceptance
is recorded in [TESTING.md](TESTING.md); it does not certify the entire campaign.

To undo only this controls import, close the native game and restore the native
save folder's `.native-controls-before.cfg` over its `GPOLICE.CFG` (use
`config/native-default.cfg` if that backup is empty). Remove only that folder's
`.native-controls.ini`, retaining `.native-controls-import.json` so the launcher
does not import again. This restores the pre-import keys/settings and disables
the new flight adapters. The original mod installation is never involved.
