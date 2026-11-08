# Control Setup

Open **Options → Control Setup**. **Mouse and keyboard** puts each action on one row, with separate slots for its key and mouse input. **Gamepad** edits the pad layout and selects the device. Both tabs share one draft. **OK** saves both tabs and returns to Options. **Cancel** discards both. The original and remastered frontend styles use the same controls and hit areas. The main menu starts a built-in flight demo after 30 seconds of inactivity. Escape returns to the main menu. Options and Control Setup keep the idle timer reset while you edit.

Click an action, then press a key or a mouse button, or move the wheel. On the Gamepad tab, press a button, move a stick or trigger, or press a hat direction on the selected device. The opening press is excluded from capture. During capture, Escape cancels and Backspace or **Clear binding** empties the selected slot. Outside capture, Delete clears the selected slot. Assigning an input already used in the same context moves it from its previous action. Separate contexts permit combinations such as using one button for flight and for confirming a menu selection.

The wheel scrolls the action list and the scrollbar accepts clicking and dragging. Up/Down selects a row, Page Up/Down moves by a page, Home/End selects the first tab or OK, and Enter activates the selection. Left/Right selects a slot or adjusts an option. For mouse-only editing, the arrows change an option and clicking an on/off value toggles it. Restore defaults stages changes on the displayed tab. The Gamepad tab retains the selected device when restoring its layout.

## Defaults and existing profiles

The flight defaults match the active Mint profile checked on 8 November 2026 in both the native INI and the keyboard table in the saved GPOLICE.CFG.

| Flight control | Default |
| --- | --- |
| Pitch / turn | Down and Up arrows / A and D, plus relative mouse look |
| Forward / reverse thrust | W / S |
| Airbrake | Left Shift |
| Hover up / down | Space / Left Ctrl |
| Strafe left / right | Q / E |
| Fire | F and Left Click |
| Scan | Right Click |
| Change view | C |
| Next / previous weapon | V or wheel up / wheel down |

On both tabs, a full-width **Debug controls** heading separates the last navigation binding from **Free camera**. The column heading continues to identify the section as you scroll farther down. Mouse clicks on the divider are ignored, and keyboard navigation skips directly between the adjacent actions. Debug bindings start blank. Free camera, camera travel and boost, speed adjustment, time-stop, HUD, shadows, bloom, all twelve FOV choices, mission selection, the weapons editor, recording, playback and its transport each have a binding. Bind the camera movement actions as well as the toggle if you want to fly it. Existing feature settings and context still govern availability. For example, the weapons editor opens from pause and the mission selector opens from the main menu. Escape remains available for leaving menus and demo playback. Main-menu and pause hints use configured bindings.

A new configuration uses these keyboard defaults. An older installation with `Controls.ApplyKeyboard=false` opens with the fourteen actual keys from the loaded game configuration. Editing an aircraft or strafe key and accepting the edit enables the INI keyboard override. A mouse-only or gamepad-only save preserves the existing keyboard policy. The editor never needs to edit campaign files to install a binding.

## Gamepads

Automatic selection prefers an SDL-recognised gamepad and shows its reported name. Use the Device arrows to choose an individual connected pad. A specific selection waits for that unit on disconnect. The keyboard and mouse can operate the menu while it is absent. Devices of the same model are distinguished by their connection order. Their ordering can change after unplugging or restarting with a different arrangement.

The default Modern layout uses right stick for look, left stick forward/back for thrust, bumpers for strafe and D-pad up/down for hover. Right trigger fires and left trigger advances weapons once per squeeze. Left stick click brakes, right stick click scans, Back changes view and Start pauses. Bottom/right face buttons confirm/go back in menus. Flight, menu navigation, paging, pause, movie skip and debug actions can each be captured. Each stick direction can be edited independently and the look directions retain proportional response.

A Modern mapping is shared across devices. SDL translates the semantic positions to the selected pad's physical controls. For example, the bottom face button matches an Xbox A and a PlayStation Cross even if their USB button numbers differ. Extra buttons, axes and hats outside SDL's map are also assignable. Raw bindings use the numbers reported by the driver and may need remapping on another model. A joystick without an SDL mapping uses conventional stick/button order and a hardware D-pad hat when available. Select it explicitly and teach any differing positions. The optional sequel layouts and the older custom INI profile remain available under Layout. Choose Modern / editable to change individual actions. [Controller profiles](NATIVE-CONTROLLER.md)

## Input, drawing and persistence

The original menu callback still owns entry, the Control Setup title, background and return to Options. At its active input branch the native editor in `src/control_menu.c` takes over. The original shared drawing callback renders and positions the metallic Control Setup title. For this editor’s descriptor, the callback returns just before drawing the old panel. The native editor then draws the tabs, action list and footer below the original title. The mouse labels come from `gp_mouse_label` and use the same saved button codes as before. Physical pointer motion and button edges run the original frontend activity check immediately, including while entering Control Setup from Options. This prevents a quick mouse click between the original 100 ms checks from selecting the previous keyboard highlight. The editor shares the graphics page's panel, font atlas, arrow drawing, scrollbar math and original target cursor. Mouse hits use the same logical 640 × 480 coordinates and 16-pixel cursor hotspot used for drawing. Graphics Setup can replace its art and change CRT presentation without changing this logic.

`src/binding_actions.inc` enumerates actions once for the editor, pad defaults and configuration schema. The SDL adapter in `src/dinput.c` and `src/pad_mapping.inc` owns device handles, capture, held inputs and transitions. The selected device has a separate preview handle while editing. Gameplay continues to use accepted settings until OK. Directional analog magnitude drives look speed. A held fire or thrust signal and a one-shot scan or weapon cycle keep their respective behaviours under remapping.

SDL mouse events identify buttons 1–255. The adapter keeps the full button set separately from the original four-button DirectInput packet. The saved numeric codes retain 1–8 for the first buttons and 9/10 for wheel up/down. Codes 11/12 are wheel left/right, and physical button 9 and higher use the button number plus four. The adapter accumulates fractional scroll input before the existing detent and repeat limiter. Software that exposes a mouse control as a keyboard key can be bound through the key slot.

`GPoliceNative.ini` remains the settings file. Keyboard, Strafe and MouseBindings retain their existing keys. PadMap contains the editable layout. DebugKey and DebugMouse contain the physical inputs for the optional tools. MenuKey and MenuMouse supply shortcuts for navigation. Original Escape/Enter and navigation keys are available for recovery. On OK the editor compares the draft with its opening snapshot. The INI writer merges unrelated changes, checks for conflicting edits and validates the merged keyboard layout before replacing the file. An error leaves the editor open with its draft. Restore defaults and OK recover the checked layout without replacing graphics settings or saves.

## Verification

The [title and section layout check (public measurements)](measurements/control-setup-layout-20261108.json) covers the restored artwork, click labels and transitions into the debug bindings on both tabs in Original and Recommissioned styles. Changes to this presentation take effect when the rebuilt game starts. The section heading is drawn by the editor and has no saved binding. Its insertion does not require a settings migration.

[Recorded checks and their scope (public measurements)](measurements/control-setup-20261108.json) cover two SDL virtual controllers, passive enumeration of the connected Xbox 360 controller, and settings changes in the running game. The original style was selected and applied from Graphics Setup during a game session. Verification used a private X display, copied settings and saves, and a hardware-free audio sink. One extended Original-style run exposed a crash after an idle demo. The frontend cache had already converted a HUD font cell to the HD atlas coordinates and tried to convert it again during replay. Frontend replay now draws the prepared cell once. The pixel regression draws real glyphs from both installed atlas sizes and compares the first and repeated frontend frames with gameplay. [Menu command cache](NATIVE-FRONTEND-CACHE.md)

The preceding executable is retained at `local/bloom-perf-20261108/before-native` with SHA-256 `f51e704fdc2c1b1e4737c08e8e8ae3c3a4166d446e35c10d62adf2f41678df53`. For a software rollback, run a separate copy of that executable, or build the preceding local revision `4e5abca` in a separate checkout, and pair it with a pre-editor native INI. The older parser predates the added mapping sections. Campaign saves use the existing format. Windows, physical button actuation on additional mouse and gamepad models, and campaign-wide play remain unverified.
