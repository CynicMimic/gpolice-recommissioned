# Native gamepad controls

Select a device and edit the Modern layout under **Options → Control Setup → Gamepad**. Each directional input, flight action, menu shortcut and debug tool has a binding. See [device selection, capture and persistence](CONTROL-SETUP.md). The profile names and default positions below also apply to the new screen.

The Games menu launches Recommissioned with the `modern` profile on this Mint installation. The same SDL button and stick positions apply to the Xbox 360 and other mapped controllers. You can connect a pad before launch or during play and continue to use the keyboard and mouse.

| Input | Default action |
| --- | --- |
| Right stick | Turn and pitch. Push forward to lower the nose. |
| Left stick forward / back | Forward / reverse thrust |
| LB / RB | Strafe left / right |
| D-pad up / down | Hover up / down |
| RT | Fire the selected weapon while held |
| LT | Select the next equipped weapon once per squeeze |
| Back / Start | Change view / pause. Start also skips an opening movie. |
| L3 / R3 | Hold for airbrake / press to scan |
| D-pad, A / B in menus | Navigate, confirm / back. The Graphics menu also accepts bumper paging. |

On PlayStation-style pads A/B are the bottom and right face buttons, Back is Select/Share and the triggers are L2/R2. Printed letters can differ on other controllers. Both bumpers together release the strafe command. Movement, banking and coasting also apply to Q/E and mouse buttons bound to strafe. [Strafe response and speed](WOJ-STRAFE.md)

Left/right motion on the left stick has no assigned action. Left-stick thrust uses the native forward and reverse actions after the stick crosses the dead zone. Right-stick rotation scales with deflection. The default dead zone is 5120 on SDL’s signed 32768-unit axis range. Full look deflection at 600 counts per second turns at 90 degrees per second. Keyboard and wheel can select weapons, and RT fires the current selection.

## Choosing a profile

Open **Options → Control Setup → Gamepad**. Use **Device** to choose a connected controller and **Layout** to choose a profile. Select **Modern / editable** to change individual bindings, then click **OK**. For a manual INI edit, set the following values in `build/GPoliceNative.ini` and restart.

```ini
[Controller]
Enabled = true
Profile = modern
InvertPitch = false
StickDeadzone = 5120
StickCountsPerSecond = 600
```

Fresh installations and INIs without pad settings use these defaults. Existing explicit profiles, disabled controllers and custom bindings are honored. Older files with pad options but no profile retain `custom` and its 8000-unit default dead zone. The current Mint installation was switched from `weapons-of-justice` by editing its single Profile line. To restore its previous layout select that profile and restart. The pre-change executable and INI are in `local/modern-strafe-backup/`.

## Optional original PlayStation layouts

Both sequel profiles steer with the left stick or D-pad. Start pauses, Back changes view, L3 brakes and R3 scans. A confirms and Y goes back in their menus. [PAL disc investigation](WEAPONS-OF-JUSTICE-CONTROLS-20261107.md)

| Flight action | `weapons-of-justice` | `weapons-of-justice-analog2` |
| --- | --- | --- |
| Forward / reverse | A / Y | Right stick forward / back |
| Strafe left / right | LT / RT | Right stick left / right |
| Hover up | LB or both triggers together | LB |
| Fire cannon / secondary | X / B | RT / LT |
| Cycle secondary | RB | RB |

These two profiles translate separate cannon and secondary commands into the PC engine’s single selected slot. The adapter reads the current slot and inventory, issues the original selection edges, then asserts Fire when the requested slot is active. The engine controls targeting, cooldown, ammo, HUD and audio. The optional `custom` profile reads the ten editable `[ControllerBindings]` actions. Set `Enabled=false` for keyboard and mouse alone.

## Other controllers and device ownership

SDL normalizes the active device into named buttons and axes. The native bridge opens one mapped controller, watches for removal and re-enumerates on hotplug. Held inputs crossing a focus, mode or device boundary must return to neutral before they can act again. The graphics menu now takes normalized keys from the same device as the game. Movies receive a single Escape key event on a Start edge because the original movie loop does not poll flight controls.

The game ships an offline snapshot of SDL_GameControllerDB at revision `07af1d50187e94c861c9f9f5d8a55b148f11306b`, with its zlib license. It contains 2,280 mapping rows across platforms, including 747 tagged Linux. On this Mint installation SDL reported 453 newly registered device identifiers after loading it. These are database counts. The physical Xbox 360 and virtual fixtures have individual test results below. To add an unrecognized gamepad, place a matching SDL mapping in `gamecontrollerdb.txt` beside the live INI. The game logs the name and GUID of an unmapped joystick. It loads bundled mappings, then the INI-side file, then an explicit `SDL_GAMECONTROLLERCONFIG_FILE`. SDL's inline mappings retain their own hint priority. The pad's actual button and axis capabilities determine which controls are available. [Upstream mapping format](https://github.com/mdqinc/SDL_GameControllerDB) · [Included license](../assets/controllers/LICENSE)

## Modern profile verification on Mint

The installed native ELF opened the plugged-in Xbox 360 (045e:028e), loaded `modern` and presented an original movie. A private Mission 4 run using the same release objects exercised the buttons. RT took the cannon from 99 to 89. LT selected slot 5, held it through the next poll window, and RT took that slot from 20 to 17. Hover up and down reached signed vertical velocities of +6096 and −6096. The right stick changed heading and pitch independently. Start paused, A resumed, B returned from Graphics and the controller confirmed Quit with exit code 0. The R3 scan test confirmed the input edge with an empty reticle. The release and its private fixture used copied saves for these checks. All 13 live save files matched their pre-test hashes. [Measurements and private run locations (reference)](HISTORICAL-REFERENCES.md#ref-521f9b8b3382)

## Earlier PAL profile verification

The shipped PAL disc was booted privately to its Controller → Button Configuration screen. Digital, Analog 1 and Analog 2, the face and shoulder buttons, menu legends and per-craft help are visible in the captures under `local/woj-pal-runtime/`. The [disc evidence (reference)](HISTORICAL-REFERENCES.md#ref-7b21df7567c6) separately records REA identification, original code execution and the remaining limits.

Xbox device 045e:028e exposed six SDL axes and fifteen standard buttons. The installed ELF opened it using the sequel profile and presented the intro movie on a private X display. Automated button presses came from separate SDL virtual devices, including a reordered USB-style layout with a hat D-pad. Private Mission 4 trials observed independent cannon and rocket ammunition, changing secondary selection, strafe direction, pitch, pause and return. The [native verification record (reference)](HISTORICAL-REFERENCES.md#ref-acf9deebc77f) identifies the tested builds, raw runs and exact results. The release run spent two rockets with B (15 to 13, cannon still 99) and eight cannon units with X (99 to 91, rockets still 13). RB then selected slot 5. Start paused, A resumed, the graphics menu accepted shoulder paging and Y returned. The controller selected Quit and confirmed it, producing exit code 0. The mission-selection fixture used keyboard shortcuts to select the same starting mission. The final run recorded 32 frames as screenshots and 146.10 seconds of private stereo sound. The uninstrumented release passed 123/123 regressions in 32.34 seconds. All 13 live save files still matched the pre-test copies. Physical thumbstick feel, mechanical buttons, vibration and additional real controller models were outside the automated check.

To return to the previous controls, choose `Profile=custom` with the desired bindings, or set `Enabled=false` for keyboard/mouse alone. To roll back the whole feature on the Mint host, revert the local implementation commit and rebuild before launching. `local/woj-restore-20261107/` contains the original Mint executable and live INI as they were before this feature. Back up subsequent personal INI edits before restoring that older file. The campaign save tree is separate.

## Running the virtual fixture on a machine with a controller attached

Mint's SDL 2.30 enumerated the attached Xbox 360 pad before the synthetic
device in `input-events`. The test pressed A on the virtual device while the
adapter read the physical pad, so the menu-confirm assertion failed. The
fixture now sets SDL's controller allowlist to the basic virtual device's USB
identity, 0000:0000, before initializing the controller subsystem. This hint
lives only in the fixture process. At that Mint restoration checkpoint, the game retained its exported selection and bindings. The modern profile is the current default. On the Mint
host the same menu-confirm test failed without the filter and passed with the
physical controller still attached. Removing the hint restores the previous
fixture behavior.

The optional `GP_TEST_INPUT_CAPTURE=1` X11 branch explicitly unacquires the
mouse before destroying its private window. Its next Unacquire correctly
returns S_FALSE (already released), while the ordinary fixture expects S_OK.
The fixture checks the exact result for each path before reacquiring the
mouse for the analog motion test.
