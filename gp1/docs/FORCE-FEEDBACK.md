# Flight stick force feedback in GP1

**27 December 2026.** The Linux players use the original PC game’s weapon and impact requests to move a compatible joystick. The game chooses the effect, its strength and when it should stop. The host converts the request to a force the Linux driver can play. Both architectures have been checked with a simulated stick. Physical direction, feel and driver compatibility still need a hardware trial.

## Set up a stick

1. Start GP1 from Games or run `python3 scripts/play_native.py` in `gp1`. Add `--32` for i686.
2. In **Options → Controls → Gamepad**, set **Device** to the stick by name and keep **Gamepad input** on. Choose **Modern / editable** to [bind the axes and trigger](CONTROL-SETUP.md). A raw joystick may need individual bindings.
3. Set **Force feedback** to **On** and choose **Force strength (%)**. The stick can move when a mission starts. Start low and keep the stick clear. Use Left or Right to adjust strength in steps of five. Select **OK** to save and apply, or **Cancel** to discard the draft.
4. In flight, try a short cannon burst. The force should end on release. The **Force feedback** switch or zero strength disables stick forces. **Vibration** independently controls the [existing gamepad pulses](NATIVE-CONTROLLER.md).

GP1 uses one selected input device. Auto prefers a mapped gamepad. With stick output enabled it can also pick an SDL flight stick. Select a stick explicitly when a pad is connected or the driver reports an unknown joystick type. GP1 permits an unknown type only for an explicitly selected raw joystick. A named device that disappears waits for reconnection. Check the name after reconnecting two identical units.

### Settings

Both builds normally use `build/GPoliceNative.ini`. `--legacy` selects `build/GPoliceLegacy.ini`. An existing file supplied with `--config` takes precedence. Edit while the game is closed, then restart. The [normal](../config/GPoliceNative.ini) and [legacy](../config/GPoliceLegacy.ini) templates and missing keys use these values.

| Key in `[Controller]` | Default | Meaning |
| --- | --- | --- |
| `Enabled` | `true` for Modern | Turns controller input and output on or off. |
| `Device` | `auto` | Use the menu to store the selected SDL identifier and ordinal. |
| `ForceFeedback` | `false` | Set to `true` to allow the game to move a supported stick. |
| `ForceStrengthPercent` | `50` | Integer 0–100. At 100 the original nominal amplitude is preserved. |
| `Vibration` | `true` | Allows gamepad or raw joystick rumble when the controller is the last input. |

The switches accept `true`, `false`, `1` or `0`. [The schema](../src/config_schema.inc) and [parser](../src/config.c) reject invalid values. Correct or remove the affected line, then run the [launcher check](NATIVE-CONFIG.md#launcher-validation). Feedback keys alone do not select an older binding profile. [Control Setup](../src/control_menu.c) saves the draft through the [INI store](CONFIG-PERSISTENCE.md). Gamepad **Restore defaults** keeps the device, turns forces off, restores 50% strength and turns vibration on.

## If the stick stays still

Look for `[controller]` and `[force]` in the game log. A successful probe prints strength, available slots and supported effects. Controls can work even when the stick has no force output.

- SDL 2.24 or later must expose the selected [joystick path](https://wiki.libsdl.org/SDL2/SDL_JoystickPath). A missing path, permission error, device identity mismatch, zero available capacity or a rumble-only driver leaves normal input and vibration available. Check that the desktop session has read/write access to that joystick’s Linux event node. Reconnect the stick or reapply settings after correcting the issue.
- A stick can support only some effects. A missing square or descending sawtooth falls back to sine where available. Unsupported effects are skipped. A failed upload gets one retry after reclaiming unused slots. A driver can still reject a force. See the capability and failure messages, then try another weapon.
- A successful stick connection takes priority over rumble on that device. The game can send forces even if a keyboard key fired the weapon. To use only the previous pulses, switch **Force feedback** off and leave **Vibration** on. There is no output test in the menu.
- The spring is available to the PC dispatcher. No permanent centring force is added. The driver’s own centring behaviour may still be present.

## From the original game to the stick

The earlier investigation found the dispatcher in both players. PC OEM v1.19.2 checks for a joystick and the feedback option before sending events. Simply setting those two global flags would also switch the original input polling away from the keyboard and mouse path used by the native controls.

1. [CMake](../CMakeLists.txt) runs [force_gates.py](../scripts/force_gates.py) over 14 prepared units. Only build-directory copies change. At 31 pairs of force checks, the two original reads of `0x53da78` and `0x53da7c` use the host’s live state. The prepared translation includes repeated entry paths. The generator checks 616 operands and 37 copies of four random draws. Direction randomness uses the OEM formula on an independent stream so enabling a stick cannot advance the mission random generator. A changed site or count fails the build. Review the translated instructions and aliases before changing the list.
2. [Device selection](../src/pad_mapping.inc) and [dinput.c](../src/dinput.c) retain SDL input and rumble. The host opens a separate Linux output handle for the selected eligible device. [controls.c](../src/controls.c) verifies a live player and flight input, then arms the output. The old comparisons of hull and weapon cooldowns still drive rumble. They do not choose the stick waveforms.
3. [force_feedback.c](../src/force_feedback.c) supplies the nine effect objects the PC setup at `0x482b8f` would have constructed. The object pointers occupy `0x53da80–0x53daa0`, with presence flags at `0x53be48–0x53be68`. The original dispatcher at `0x48404c`, update at `0x4846dc`, stop at `0x48475c` and stop-all at `0x4848f0` still execute. For example the cannon requests mask 1 and the secondary call at `0x44705d` requests `0x1000000`. These requests carry more information than the three motor pulses.
4. The adapter implements the DirectInput effect methods used by those routines. It reads only fields selected by each partial `SetParameters` request. It preserves timing, phase, signed offsets, gain and envelopes across updates. A combined magnitude and direction request sets the directed load, including release at zero. A direction or gain update alone cannot restart a stopped load.
5. [stick_force.c](../../shared/stick_force.c) converts the [effect description](../../shared/stick_force.h) to [Linux force feedback](https://docs.kernel.org/input/ff.html). It accepts only the selected `/dev/input/eventN`, checks the reported vendor and product when available, and queries effect bits and storage. It leaves other nodes, device-wide gain and autocentre alone. The host serialises driver operations with the input mutex. The event watch can stop output without writing guest memory.

The seven periodic objects start with these PC parameters. The dispatcher can reprogram the same object for different weapons. The four-byte signed load at `0x53da84` is represented as a constant force. The two-axis spring at `0x53daa0` uses equal left and right coefficients. These are translations of the PC requests. The original driver’s mechanical response has not been measured.

| Object | Initial waveform | Period in ms | Duration in ms | Magnitude out of 10000 | Fade in ms |
| --- | --- | ---: | ---: | ---: | ---: |
| `53da80` | Sine | 500 | 500 | 10000 | 0 |
| `53da88` | Descending sawtooth | 70 | Sustained | 4000 | 0 |
| `53da8c` | Sine | 150 | 500 | 10000 | 200 |
| `53da90` | Sine | 1000 | Sustained | 10000 | 0 |
| `53da94` | Square | 200 | 200 | 10000 | 0 |
| `53da98` | Descending sawtooth | 20 | 500 | 5000 | 500 |
| `53da9c` | Sine | 150 | 500 | 5000 | 300 |

The driver gets milliseconds, an unsigned 16-bit turn for polar direction and phase, and a signed amplitude scaled by the original gain and player percentage. For example 4000 at full effect gain and 50% strength gives 6553 on a 32767 scale. Sustained effects run for at most two seconds per command and renew after 1.5 seconds of continuous flight polling. A stalled game cannot leave one running indefinitely. Exiting flight, pausing, a movie, focus loss or reconfiguration stops active forces. Unplugging, changing device and [exiting the player](../src/main.c) also release the uploaded effects and close the handle.

## Verification

The [source checks](DEVELOPMENT.md#source-20261229) use simulated output. A real stick is still needed to check the direction and feel of each effect.
