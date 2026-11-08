# Native optional keyboard override

**Controls update, 8 November 2026.** The native game now uses [Mouse and keyboard and Gamepad setup](CONTROL-SETUP.md). Debug shortcuts start unassigned. Key names and menu instructions below describe the earlier bindings used for the recorded feature checks.

`[Controls] ApplyKeyboard=false` preserves the original game's saved controls
and in-game edits. `[Keyboard]` records the user's preset without continually
reapplying it. Setting `ApplyKeyboard=true` applies that INI preset inside the
native executable immediately after the original CFG reader returns. Restart
after editing the INI. No launcher rewrites the CFG to implement this feature.

The override selects the original keyboard controller and replaces its fourteen
action bindings. Joystick, graphics, audio and other preferences are untouched.
The game applies it after loading the original CFG and when you confirm an edit in Control Setup. With the override disabled, the editor initially shows the keys from the loaded CFG. Saving an aircraft or strafe key enables the override and applies the new binding immediately.

This port follows the old `docs/CONTROLS.md`, `scripts/launch-configured.py`
keyboard policy and C055 unbound-key support. `KEY_NONE` means unbound and may
repeat. Assigned keys must be unique physical keys; `KEY_NUM_LOCK` and
`KEY_KP_NUMLOCK` refer to the same physical key. Use the Mouse column for a mouse input and the Gamepad tab for a pad input.

Escape, Return and keypad Enter are reserved for menu navigation. Enabled strafe keys must be distinct from each other and from the fourteen aircraft keys. Debug actions start unassigned. Invalid tokens,
reserved/duplicate bindings and malformed enabled strafe choices produce a
clear native startup diagnostic before any keyboard/controller write. When
`ApplyKeyboard=false`, unused preset values are not interpreted by this module
and it does not access guest memory at all. The main INI parser still checks
ordinary syntax and option names.

## Original boundary and data

The original startup function `424D68` calls CFG reader `41D9D4` at `424D76`.
The reader restores `5009B4`, the active-table pointer, to `50097C`. This is
before startup copies controller preference `506D48` into runtime `5324B8` and
the fourteen active bindings into menu working table `52CDB8`.

The new callback resolves every requested token against the original 119-entry
five-byte table at `504AEA`, reached through `504D40`; each entry has a 32-bit
string address and one-byte physical scan code. Exact token spelling, the
leading blank/newline in original names, and physical aliases come from that
table. The module adds only `KEY_NONE -> 255`, matching the already integrated
native keyboard codec. It rejects unexpected table pointers at this exact OEM
boundary rather than writing through an unknown destination.

After all fourteen bindings and enabled strafe reservations validate, the module
copies 56 bytes into active table `50097C` and parsed keyboard table `52CD80`,
then sets controller preference `506D48` to `E0` (KEYBOARD). Original startup
continues and creates its own runtime/menu copies. There is no code-byte patch,
new input polling, host key remapping, or original-file write.

## Integration

Add `src/keyboard_config.c` to the executable. After the main native configuration
is loaded and before starting the original entry point:

```c
gp_keyboard_configure(&config);
```

The options are copied; the caller does not need to keep a borrowed object alive.
`gp_keyboard_configure(NULL)` disables the feature. `gp_keyboard_config_loaded()`
is inserted immediately after the one `424D76` call by:

```sh
python3 scripts/integrate_keyboard_config.py --exe "$exe"
```

Run this in the source-generation pipeline with the other native integrations.
It checks the exact OEM SHA256 and one expected seam, is idempotent, and rejects
missing/duplicate seams or missing source headers without writing files. It
does not conflict with the controls, camera, renderer or music hooks.

Mark `Controls.ApplyKeyboard` and the fourteen Keyboard schema entries active
when this is linked and integrated. Leave the default override disabled.

## Validation and limits

Completed without launching a game:

- Native module compiled with C11, `-Wall -Wextra -Werror`.
- `tests/keyboard_config.c` passed against an independent token-table fixture:
  disabled/no guest-memory access; exact requested preset; repeated KEY_NONE;
  physical Num Lock aliases; reserved keys; enabled strafe conflicts; invalid
  table pointers; transactional rejection; later in-game edit preservation;
  unchanged runtime/menu-copy values pending original startup; unchanged CPU,
  flags and x87 state.
- The same adapter test passed against the actual original OEM DGROUP data.
  The optional executable argument is opened read-only to copy initialized
  data into an isolated test arena. No original executable code is mapped or
  executed. The helper accounts for Watcom's zero VirtualSize sections using
  their initialized raw-data sizes, as existing `prepare.py` already does.
- `tests/keyboard_config_integration.py` passed all three checks: one idempotent
  hook; failure without writes for missing/duplicate seam/header; and integration
  plus C syntax verification in a disposable copy of actual `recomp_0022.c`,
  leaving the working generated source unchanged.

CTest target: `tests/keyboard_config.c`, `src/keyboard_config.c`, `src/config.c`;
include `src`, link `hle`, compile with `-UNDEBUG`, run with dummy SDL video/audio.
The Python integration suite needs no original assets. An optional additional
adapter invocation with the original OEM path verifies its real table.

Actual game acceptance remains to be done after root integration: launch with a
private INI override, inspect/remap controls in the original menu, restart with
override disabled and confirm the saved edit persists. No fresh-install default
migration policy, native mouse-settings UI or Windows runtime is implemented by
this narrowly scoped module.

## Bounded live verification, 2026-11-01

The private Mission2 run `local/stage3/keyboard-fov-mission2` used a copy of the
user save and a separate INI with Fire=KEY_B and ApplyKeyboard=true. During
ordinary flight, every observed B-held sample produced Fire mask0x10; F-held
samples produced0. The original saved key table contained physical scan48,
and a captured frame showed a cannon shot. The run remained alive through the
34-second bound with no X11 errors. Its verified hardware-free audio sink
recorded2,432,027 nonzero PCM samples and cleaned up successfully. This proves
this configuration path, not campaign completion or every keyboard/menu edit.
Evidence: `evidence/keyboard-projection-stage3.json`.

## Restored developer screens — updated 2026-11-03

B opens the ammunition editor while paused with a player present. L opens
campaign-level selection at the main menu. These shortcuts are scoped to their
menus, so they do not require new flight-key reservations or binding entries.
The separate `[Debug] LevelSelection` boolean controls access to L without
affecting campaign saves.
They were unassigned in the checked live preset and saved keyboard controls
on 2026-11-03;
the former F5/F6 shortcuts are no longer active for these screens. Future
in-game rebinding of B or L can create an overlap and should be reviewed.
Arrows navigate/edit, Enter applies/selects, and Escape cancels. See
[the full controls and implementation guide](DEBUG-TOOLS.md) for bounds,
negative-value handling, campaign progression and the original New Mission path.

R now starts or stops recording directly during flight or from the ordinary
pause screen. Starting does not pause or restart the mission. The native
`ApplyKeyboard=true` override reserves physical R (`KEY_R`, scan `0x13`) and
rejects an overlapping flight or enabled strafe binding before writing controls.
R was unassigned in the checked preset and saved mapping. Original in-game
rebinding and a saved CFG loaded with `ApplyKeyboard=false` can still contain an
R assignment: remove that overlap in Control Setup if present, because both the
legacy action and recording shortcut can otherwise respond. The port does not
silently rewrite existing saved bindings. P remains a browser shortcut in pause
or at the main menu.

During native playback only, K plays/pauses, H hides/shows the transport bar,
Left/Right seek five seconds, and Home/End seek the endpoints. Hold Left Alt to
use the bar's mouse pointer and timeline; releasing it restores spectator look.
These playback controls do not reserve or replace ordinary flight bindings.
Space and Ctrl remain free-camera rise/descent. Keyboard transport still works
with the bar hidden, and `[Demo] ShowControls` sets its starting visibility.
See [demo controls and capture limitations](DEMO-TOOLS.md).

G was verified unassigned in the current saved keyboard profile and INI preset on 2026-11-05, then reserved for [selective bloom](SELECTIVE-BLOOM.md#g-toggle--2026-11-05). It does not rewrite existing saved bindings.

The [global G shortcut](SELECTIVE-BLOOM.md#global-g-toggle--2026-11-06) now also works in menus, paused scenes and demo playback. It observes the physical key without consuming original text-entry events; typing G also changes bloom. Existing saved mappings remain untouched.
