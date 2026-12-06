# Original prototype controls

Graphics Setup is now a native scrolling page: arrows/D-pad select and change,
Enter/A activates Cancel/OK, Escape/B cancels, and wheel/Page Up/Page Down scroll.
Hover highlights rows and buttons under the original target cursor. Mouse arrows change one step; limit arrows are grey and inactive. The scrollbar and enabled numeric
sliders can be clicked and dragged. Clicking labels or values only selects a row.
Mouse movement retains the original menu sensitivity. One click
on OK saves and returns; one click on Cancel discards and returns. See
[Graphics Setup](GRAPHICS-MENU.md) for apply timing and display recovery.


These mappings were read from the configuration written by the original native
game during the successful private menu/exit run, not inferred from the separate
restoration's modern layout. Source: local/native-menu-exit/saves/GPOLICE.CFG.
The current primary controller is KEYBOARD. Native Mission 1 testing verifies
steering in both directions, both pitch directions, hover up, forward thrust and
pause/resume. Full mission acceptance and the remaining controls are still under
test; the complete mapping itself is directly observed.

| Action | Original default |
|---|---|
| Pitch down / up | Up / Down arrow |
| Turn left / right | Left / Right arrow |
| Increase / decrease thrust | Right Shift / Right Ctrl |
| Hover up / down | S / X |
| Fire | Left Ctrl |
| Airbrake | Left Alt |
| Scan | C |
| Change view | Space |
| Next / previous weapon | A / Z |

Keyboard menu navigation uses the arrows and Return. Escape skips the original
movies and opens the quit prompt from the main menu. Selecting Yes and pressing
Return exited the native program with status 0 with isolated audio active.
In flight, Escape opens the original pause menu and Return resumes. The mission
quit confirmation arranges Yes/No vertically; Up selects Yes. Its default No
returns to flight. A scan uses a short C press followed by maintaining the target
in the acquisition box; holding C can repeatedly reset scan progress.

The menu draws its own cursor and accumulates relative DirectInput counts. At
the tested 2x presentation scale, 20 horizontal counts move it 40 screen pixels.
Its hit-test hotspot is 16 guest pixels down/right of the stored cursor position.
Use the probe's `move` and `button` actions to reproduce actual mouse movement;
absolute `click` coordinates are inappropriate while relative capture is active.
Relative movement, direction reversal and a real button action that returns
from the quit prompt to the main menu have passed. See INPUT-ADAPTER.md.

The native prototype does not load the normal restoration DLL or its modern
WASD/mouse-flight extensions. Do not apply that installation's bindings when
interpreting this prototype's control tests.
